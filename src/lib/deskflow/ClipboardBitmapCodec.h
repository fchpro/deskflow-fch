/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

//! Compresses clipboard bitmaps for the network
/*!
Clipboard bitmaps are uncompressed DIBs (a 4K screenshot is ~25 MB), which
stalls input and can starve keep-alives on slow links. The payload keeps the
DIB header/masks and any trailing bytes verbatim and stores only the pixel
rows as a lossless PNG, so the receiver rebuilds the original DIB exactly
(row padding is zero-filled).

Payload: "DFPB" | u32 prefix size | prefix | u32 suffix size | suffix | PNG.
Sizes are big-endian like the rest of the protocol.
*/
namespace deskflow::clipboard {

//! Wire-only clipboard format id for a PNG-compressed bitmap.
/*!
Deliberately outside IClipboard::Format so peers that predate it skip the
entry (they drop the image but keep the connection).
*/
inline constexpr uint32_t kWireFormatPngBitmap = 3;

//! Encode a 24/32bpp uncompressed DIB; nullopt for any other layout.
std::optional<std::string> encodeDibAsPng(std::string_view dib);

//! Rebuild the DIB from encodeDibAsPng() output; nullopt if invalid.
std::optional<std::string> decodePngToDib(std::string_view payload, std::string *nativePng = nullptr, size_t maxBytes = SIZE_MAX);

} // namespace deskflow::clipboard
