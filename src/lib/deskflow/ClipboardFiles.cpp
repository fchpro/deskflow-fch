/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/ClipboardFiles.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QtEndian>

namespace deskflow::clipboard {
namespace {

constexpr int maxFiles = 128;

bool validName(const QString &name)
{
  static const QRegularExpression invalid(
      R"rx([\\/:*?"<>|\x00-\x1f]|[. ]$|^(con|prn|aux|nul|com[1-9¹²³]|lpt[1-9¹²³]) *(?:\.|$))rx",
      QRegularExpression::CaseInsensitiveOption
  );
  return !name.isEmpty() && name.toUtf8().size() <= 255 && !invalid.match(name).hasMatch();
}

void putSize(std::string &out, uint32_t size)
{
  const auto be = qToBigEndian(size);
  out.append(reinterpret_cast<const char *>(&be), sizeof(be));
}

bool takeBlock(std::string_view &payload, std::string_view &block)
{
  if (payload.size() < 4)
    return false;
  const auto size = qFromBigEndian<uint32_t>(payload.data());
  payload.remove_prefix(4);
  if (size > payload.size())
    return false;
  block = payload.substr(0, size);
  payload.remove_prefix(size);
  return true;
}

} // namespace

std::string packFiles(const QStringList &paths, size_t limit)
{
  if (paths.isEmpty() || paths.size() > maxFiles)
    return {};
  std::string out;
  QSet<QString> names;
  for (const auto &path : paths) {
    const QFileInfo info(path);
    const auto name = info.fileName().normalized(QString::NormalizationForm_C);
    const auto bytes = name.toUtf8();
    if (!info.isAbsolute() || !info.isFile() || info.isSymLink() || !validName(name) ||
        names.contains(name.toCaseFolded()))
      return {};
    names.insert(name.toCaseFolded());
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
      return {};
    const auto size = file.size();
    if (size < 0 || size > UINT32_MAX || out.size() + 8 + bytes.size() + size > limit)
      return {};
    putSize(out, bytes.size());
    out.append(bytes.constData(), bytes.size());
    putSize(out, size);
    const auto start = out.size();
    out.resize(start + size);
    if (file.read(out.data() + start, size) != size || file.size() != size)
      return {};
  }
  return out;
}

QStringList unpackFiles(std::string_view payload, const QTemporaryDir &directory)
{
  if (!directory.isValid())
    return {};
  QStringList paths;
  while (!payload.empty()) {
    std::string_view bytes, content;
    if (paths.size() >= maxFiles || !takeBlock(payload, bytes) || bytes.empty() || bytes.size() > 255 ||
        !takeBlock(payload, content))
      return {};
    const auto name = QString::fromUtf8(bytes.data(), bytes.size());
    if (!validName(name) || name.toUtf8().toStdString() != bytes)
      return {};
    QFile file(directory.filePath(name));
    if (!file.open(QIODevice::WriteOnly | QIODevice::NewOnly) ||
        file.write(content.data(), content.size()) != qint64(content.size()) || !file.flush())
      return {};
    paths.append(file.fileName());
  }
  return paths;
}

} // namespace deskflow::clipboard
