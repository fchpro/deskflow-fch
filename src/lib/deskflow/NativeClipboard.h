/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QStringList>
#include <cstdint>

class Clipboard;

namespace deskflow::clipboard {

uint64_t revision();
#ifdef __APPLE__
std::string nativePng();
#elif defined(_WIN32)
bool loadPng(Clipboard &contents, const std::string &png, size_t limit);
#endif
bool readNative(Clipboard &contents, QStringList &files);
bool publishNative(const Clipboard &contents, const QStringList &files, const std::string &png, uint64_t expected);

} // namespace deskflow::clipboard
