/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/NativeClipboard.h"

#include "base/Log.h"
#include "deskflow/Clipboard.h"
#include "platform/MSWindowsClipboard.h"

#include <QBuffer>
#include <QColorSpace>
#include <QDir>
#include <QImageReader>
#include <QScopeGuard>
#include <shellapi.h>
#include <shlobj.h>

namespace deskflow::clipboard {

uint64_t revision()
{
  return GetClipboardSequenceNumber();
}

bool readNative(Clipboard &contents, QStringList &files)
{
  MSWindowsClipboard source(nullptr);
  if (!IsClipboardFormatAvailable(CF_HDROP))
    return Clipboard::copy(&contents, &source);
  if (!source.open(0))
    return false;
  const auto close = qScopeGuard([&] { source.close(); });
  const auto drop = static_cast<HDROP>(GetClipboardData(CF_HDROP));
  const auto count = drop ? DragQueryFileW(drop, 0xffffffff, nullptr, 0) : 0;
  if (count == 0 || count > 128)
    return false;
  for (UINT i = 0; i < count; ++i) {
    const auto length = DragQueryFileW(drop, i, nullptr, 0);
    std::wstring path(length + 1, L'\0');
    if (!length || DragQueryFileW(drop, i, path.data(), length + 1) != length)
      return false;
    files.append(QString::fromWCharArray(path.c_str()));
  }
  return true;
}

bool loadPng(Clipboard &contents, const std::string &png, size_t limit)
{
  QBuffer input;
  input.setData(QByteArray::fromRawData(png.data(), png.size()));
  input.open(QIODevice::ReadOnly);
  QImageReader reader(&input, "PNG");
  const auto size = reader.size();
  if (size.isEmpty() || uint64_t(size.width()) * size.height() * 4 + sizeof(BITMAPV5HEADER) > limit)
    return false;
  auto image = reader.read();
  if (image.colorSpace().isValid())
    image.convertToColorSpace(QColorSpace::SRgb);
  image.convertTo(QImage::Format_ARGB32);
  if (image.isNull() || image.size() != size)
    return false;
  BITMAPV5HEADER header{};
  header.bV5Size = sizeof(header);
  header.bV5Width = image.width();
  header.bV5Height = -image.height();
  header.bV5Planes = 1;
  header.bV5BitCount = 32;
  header.bV5Compression = BI_BITFIELDS;
  header.bV5SizeImage = static_cast<DWORD>(image.sizeInBytes());
  header.bV5RedMask = 0x00ff0000;
  header.bV5GreenMask = 0x0000ff00;
  header.bV5BlueMask = 0x000000ff;
  header.bV5AlphaMask = 0xff000000;
  header.bV5CSType = LCS_sRGB;
  header.bV5Intent = LCS_GM_IMAGES;
  std::string dib(reinterpret_cast<const char *>(&header), sizeof(header));
  dib.append(reinterpret_cast<const char *>(image.constBits()), image.sizeInBytes());
  contents.open(0);
  contents.add(IClipboard::Format::Bitmap, dib);
  contents.close();
  return true;
}

bool publishNative(const Clipboard &contents, const QStringList &files, const std::string &png, uint64_t expected)
{
  // OpenClipboard requires an owner window for EmptyClipboard + SetClipboardData.
  const auto window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr);
  if (!window)
    return false;
  const auto destroy = qScopeGuard([&] { DestroyWindow(window); });
  MSWindowsClipboard target(window);
  if (!target.open(0))
    return false;
  const auto close = qScopeGuard([&] { target.close(); });
  if (revision() != expected)
    return false;
  if (files.isEmpty()) {
    if (!contents.open(0))
      return false;
    const auto finish = qScopeGuard([&] { contents.close(); });
    if (!target.empty())
      return false;
    if (!png.empty()) {
      // WebView2 and native clipboard consumers prefer registered PNG.
      const auto format = RegisterClipboardFormatW(L"PNG");
      auto handle = GlobalAlloc(GMEM_MOVEABLE, png.size());
      auto *bytes = handle ? GlobalLock(handle) : nullptr;
      if (bytes) {
        memcpy(bytes, png.data(), png.size());
        GlobalUnlock(handle);
      }
      if (!format || !bytes || !SetClipboardData(format, handle)) {
        if (handle)
          GlobalFree(handle);
        LOG_WARN("failed to publish clipboard PNG");
      }
    }
    for (auto format : {IClipboard::Format::Text, IClipboard::Format::HTML, IClipboard::Format::Bitmap}) {
      if (contents.has(format))
        target.add(format, contents.get(format));
    }
    return true;
  }

  std::wstring list;
  for (const auto &path : files) {
    list += QDir::toNativeSeparators(path).toStdWString();
    list.push_back(L'\0');
  }
  list.push_back(L'\0');
  const auto bytes = list.size() * sizeof(wchar_t);
  auto data = GlobalAlloc(GHND, sizeof(DROPFILES) + bytes);
  if (!data)
    return false;
  auto *header = static_cast<DROPFILES *>(GlobalLock(data));
  if (!header) {
    GlobalFree(data);
    return false;
  }
  header->pFiles = sizeof(DROPFILES);
  header->fWide = TRUE;
  memcpy(header + 1, list.data(), bytes);
  GlobalUnlock(data);
  if (!target.empty() || !SetClipboardData(CF_HDROP, data)) {
    GlobalFree(data);
    return false;
  }
  return true;
}

} // namespace deskflow::clipboard
