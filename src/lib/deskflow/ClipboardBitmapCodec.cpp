/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/ClipboardBitmapCodec.h"

#include "base/Log.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>
#include <QImageWriter>
#include <QtEndian>

#include <cstdlib>
#include <cstring>

namespace deskflow::clipboard {

namespace {

constexpr char kMagic[4] = {'D', 'F', 'P', 'B'};
constexpr uint32_t kBiRgb = 0;
constexpr uint32_t kBiBitfields = 3;
constexpr uint32_t kBiAlphaBitfields = 6;
constexpr uint32_t kInfoHeaderSize = 40;
constexpr uint32_t kMaxColorTable = 256;
constexpr int32_t kMaxDimension = 65535;

// Qt maps PNG quality q to zlib level (100 - q) * 9 / 91, so 85 is level 1:
// screenshots still shrink many times over while 4K encodes stay well under a
// second. Higher levels cost far more CPU for little less data.
constexpr int kPngQuality = 85;

struct DibLayout
{
  int width = 0;
  int height = 0;
  bool bottomUp = true;
  int bytesPerPixel = 0;
  size_t stride = 0;
  size_t pixelOffset = 0;
  size_t pixelBytes = 0;
};

// Parses the header only; callers check the pixel rows fit their buffer.
std::optional<DibLayout> parseHeader(std::string_view dib)
{
  if (dib.size() < kInfoHeaderSize) {
    return std::nullopt;
  }
  const auto *p = reinterpret_cast<const uchar *>(dib.data());
  const auto biSize = qFromLittleEndian<quint32>(p);
  const auto width = qFromLittleEndian<qint32>(p + 4);
  const auto height = qFromLittleEndian<qint32>(p + 8);
  const auto planes = qFromLittleEndian<quint16>(p + 12);
  const auto bitCount = qFromLittleEndian<quint16>(p + 14);
  const auto compression = qFromLittleEndian<quint32>(p + 16);
  const auto clrUsed = qFromLittleEndian<quint32>(p + 32);

  if (biSize < kInfoHeaderSize || biSize > dib.size() || planes != 1 || clrUsed > kMaxColorTable) {
    return std::nullopt;
  }
  if (width <= 0 || width > kMaxDimension || height == 0 || std::abs(static_cast<int64_t>(height)) > kMaxDimension) {
    return std::nullopt;
  }
  const bool rgb24 = bitCount == 24 && compression == kBiRgb;
  const bool rgb32 = bitCount == 32 &&
                     (compression == kBiRgb || compression == kBiBitfields || compression == kBiAlphaBitfields);
  if (!rgb24 && !rgb32) {
    return std::nullopt;
  }

  DibLayout layout;
  layout.width = width;
  layout.height = static_cast<int>(std::abs(static_cast<int64_t>(height)));
  layout.bottomUp = height > 0;
  layout.bytesPerPixel = bitCount / 8;
  layout.stride = ((static_cast<size_t>(width) * bitCount + 31) / 32) * 4;
  layout.pixelOffset = biSize;
  if (biSize == kInfoHeaderSize) {
    if (compression == kBiBitfields) {
      layout.pixelOffset += 12;
    } else if (compression == kBiAlphaBitfields) {
      layout.pixelOffset += 16;
    }
  }
  layout.pixelOffset += static_cast<size_t>(clrUsed) * 4;
  layout.pixelBytes = layout.stride * static_cast<size_t>(layout.height);
  return layout;
}

QImage::Format imageFormat(const DibLayout &layout)
{
  // ARGB32 is B,G,R,A in memory on little-endian, i.e. the DIB byte order;
  // the 4th byte is kept verbatim whatever the masks call it.
  return layout.bytesPerPixel == 4 ? QImage::Format_ARGB32 : QImage::Format_BGR888;
}

void appendUInt32(std::string &out, uint32_t value)
{
  char bytes[4];
  qToBigEndian<quint32>(value, bytes);
  out.append(bytes, 4);
}

bool readBlock(std::string_view &in, std::string_view &block)
{
  if (in.size() < 4) {
    return false;
  }
  const auto size = qFromBigEndian<quint32>(in.data());
  in.remove_prefix(4);
  if (size > in.size()) {
    return false;
  }
  block = in.substr(0, size);
  in.remove_prefix(size);
  return true;
}

} // namespace

std::optional<std::string> encodeDibAsPng(std::string_view dib)
{
#if Q_BYTE_ORDER != Q_LITTLE_ENDIAN
  return std::nullopt;
#endif
  const auto layout = parseHeader(dib);
  if (!layout || layout->pixelOffset > dib.size() || layout->pixelBytes > dib.size() - layout->pixelOffset) {
    return std::nullopt;
  }

  QImage image(layout->width, layout->height, imageFormat(*layout));
  if (image.isNull()) {
    return std::nullopt;
  }
  const auto *pixels = dib.data() + layout->pixelOffset;
  const auto rowBytes = static_cast<size_t>(layout->width) * layout->bytesPerPixel;
  for (int y = 0; y < layout->height; ++y) {
    const auto srcRow = layout->bottomUp ? layout->height - 1 - y : y;
    std::memcpy(image.scanLine(y), pixels + static_cast<size_t>(srcRow) * layout->stride, rowBytes);
  }

  QByteArray png;
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);
  QImageWriter writer(&buffer, "png");
  writer.setQuality(kPngQuality);
  if (!writer.write(image)) {
    LOG_WARN("clipboard bitmap png encode failed: %s", writer.errorString().toUtf8().constData());
    return std::nullopt;
  }

  const auto suffixOffset = layout->pixelOffset + layout->pixelBytes;
  std::string payload;
  payload.reserve(4 + 8 + layout->pixelOffset + (dib.size() - suffixOffset) + png.size());
  payload.append(kMagic, sizeof(kMagic));
  appendUInt32(payload, static_cast<uint32_t>(layout->pixelOffset));
  payload.append(dib.substr(0, layout->pixelOffset));
  appendUInt32(payload, static_cast<uint32_t>(dib.size() - suffixOffset));
  payload.append(dib.substr(suffixOffset));
  payload.append(png.constData(), png.size());
  return payload;
}

std::optional<std::string> decodePngToDib(std::string_view payload, std::string *nativePng, size_t maxBytes)
{
#if Q_BYTE_ORDER != Q_LITTLE_ENDIAN
  return std::nullopt;
#endif
  if (payload.size() < sizeof(kMagic) || std::memcmp(payload.data(), kMagic, sizeof(kMagic)) != 0) {
    LOG_ERR("clipboard png bitmap: bad magic");
    return std::nullopt;
  }
  payload.remove_prefix(sizeof(kMagic));
  std::string_view prefix;
  std::string_view suffix;
  if (!readBlock(payload, prefix) || !readBlock(payload, suffix)) {
    LOG_ERR("clipboard png bitmap: truncated header");
    return std::nullopt;
  }
  const auto layout = parseHeader(prefix);
  if (!layout || layout->pixelOffset != prefix.size() || prefix.size() + suffix.size() + layout->pixelBytes > maxBytes) {
    LOG_ERR("clipboard png bitmap: unsupported dib header");
    return std::nullopt;
  }

  const auto png = QByteArray::fromRawData(payload.data(), static_cast<qsizetype>(payload.size()));
  QBuffer buffer;
  buffer.setData(png);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, "png");
  if (reader.size() != QSize(layout->width, layout->height)) {
    LOG_ERR("clipboard png bitmap: size does not match dib header");
    return std::nullopt;
  }
  QImage image = reader.read();
  if (image.isNull()) {
    LOG_ERR("clipboard png bitmap decode failed: %s", reader.errorString().toUtf8().constData());
    return std::nullopt;
  }
  image = image.convertToFormat(imageFormat(*layout));

  std::string dib;
  dib.reserve(prefix.size() + layout->pixelBytes + suffix.size());
  dib.append(prefix);
  dib.append(layout->pixelBytes, '\0');
  auto *pixels = dib.data() + prefix.size();
  const auto rowBytes = static_cast<size_t>(layout->width) * layout->bytesPerPixel;
  for (int y = 0; y < layout->height; ++y) {
    const auto dstRow = layout->bottomUp ? layout->height - 1 - y : y;
    std::memcpy(pixels + static_cast<size_t>(dstRow) * layout->stride, image.constScanLine(y), rowBytes);
  }
  dib.append(suffix);
  if (nativePng) {
    // A Win32 BI_RGB bitmap can have an entirely unused (zero) alpha
    // channel. Keep the DIB exact, but make its public PNG visible.
    bool unusedAlpha = layout->bytesPerPixel == 4 && qFromLittleEndian<quint32>(prefix.data() + 16) == kBiRgb;
    for (qsizetype i = 3; unusedAlpha && i < image.sizeInBytes(); i += 4)
      unusedAlpha = image.constBits()[i] == 0;
    if (unusedAlpha) {
      QByteArray opaque;
      QBuffer out(&opaque);
      out.open(QIODevice::WriteOnly);
      if (image.convertToFormat(QImage::Format_RGB32).save(&out, "PNG", kPngQuality))
        *nativePng = opaque.toStdString();
    } else {
      nativePng->assign(payload);
    }
  }
  return dib;
}

} // namespace deskflow::clipboard
