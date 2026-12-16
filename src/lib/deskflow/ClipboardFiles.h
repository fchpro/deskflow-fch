/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QTemporaryDir>
#include <QStringList>
#include <string>
#include <string_view>

namespace deskflow::clipboard {

// Only basenames and content travel. Never resolve a path supplied by the peer.
std::string packFiles(const QStringList &paths, size_t limit);
QStringList unpackFiles(std::string_view payload, const QTemporaryDir &directory);

} // namespace deskflow::clipboard
