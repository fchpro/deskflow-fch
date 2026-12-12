/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ClipboardBitmapCodecTests.h"

#include "deskflow/Clipboard.h"
#include "deskflow/ClipboardBitmapCodec.h"

#include <QElapsedTimer>
#include <QImage>
#include <QtEndian>

#include <cstring>
#include <random>

using namespace deskflow::clipboard;

namespace {

constexpr uint32_t kBiRgb = 0;
constexpr uint32_t kBiBitfields = 3;

void put32(std::string &dib, size_t offset, uint32_t value)
{
  qToLittleEndian<quint32>(value, reinterpret_cast<uchar *>(dib.data()) + offset);
}

void put16(std::string &dib, size_t offset, uint16_t value)
{
  qToLittleEndian<quint16>(value, reinterpret_cast<uchar *>(dib.data()) + offset);
}

size_t strideOf(int width, int bitCount)
{
  return ((static_cast<size_t>(width) * bitCount + 31) / 32) * 4;
}

std::string header(uint32_t size, int width, int height, int bitCount, uint32_t compression)
{
  std::string dib(size, '\0');
  put32(dib, 0, size);
  put32(dib, 4, static_cast<uint32_t>(width));
  put32(dib, 8, static_cast<uint32_t>(height));
  put16(dib, 12, 1);
  put16(dib, 14, static_cast<uint16_t>(bitCount));
  put32(dib, 16, compression);
  put32(dib, 24, 2835);
  put32(dib, 28, 2835);
  return dib;
}

// Random pixel bytes with zeroed row padding (padding is not preserved).
std::string pixels(int width, int height, int bitCount, uint32_t seed)
{
  const auto stride = strideOf(width, bitCount);
  const auto rowBytes = static_cast<size_t>(width) * bitCount / 8;
  std::string data(stride * static_cast<size_t>(std::abs(height)), '\0');
  std::mt19937 random(seed);
  for (size_t row = 0; row < static_cast<size_t>(std::abs(height)); ++row) {
    for (size_t i = 0; i < rowBytes; ++i) {
      data[row * stride + i] = static_cast<char>(random() & 0xff);
    }
  }
  return data;
}

std::string macV5Dib(int width, int height)
{
  auto dib = header(124, width, height, 32, kBiBitfields);
  put32(dib, 40, 0x00ff0000);
  put32(dib, 44, 0x0000ff00);
  put32(dib, 48, 0x000000ff);
  put32(dib, 52, 0xff000000);
  put32(dib, 56, 0x73524742); // 'sRGB'
  put32(dib, 108, 4);         // LCS_GM_IMAGES
  return dib + pixels(width, height, 32, 7);
}

// Payload layout: magic | u32 | prefix | u32 | suffix | png
QImage payloadPng(const std::string &payload)
{
  size_t offset = 4;
  const auto prefix = qFromBigEndian<quint32>(payload.data() + offset);
  offset += 4 + prefix;
  const auto suffix = qFromBigEndian<quint32>(payload.data() + offset);
  offset += 4 + suffix;
  return QImage::fromData(
      reinterpret_cast<const uchar *>(payload.data() + offset), static_cast<int>(payload.size() - offset), "PNG"
  );
}

std::string screenshotLikeDib(int width, int height)
{
  // flat panels, gradients and dense "text" rows like a desktop screenshot
  auto dib = header(40, width, height, 24, kBiRgb);
  const auto stride = strideOf(width, 24);
  std::string data(stride * height, '\0');
  std::mt19937 random(11);
  for (int y = 0; y < height; ++y) {
    auto *row = data.data() + static_cast<size_t>(y) * stride;
    const bool textRow = (y / 18) % 3 == 0 && (y % 18) < 12;
    for (int x = 0; x < width; ++x) {
      auto *px = row + static_cast<size_t>(x) * 3;
      if (x < width / 5) {
        px[0] = 0x30;
        px[1] = 0x2a;
        px[2] = 0x25;
      } else if (textRow && (random() % 4) == 0) {
        px[0] = px[1] = px[2] = static_cast<char>(random() & 0xff);
      } else {
        px[0] = static_cast<char>(0xf0);
        px[1] = static_cast<char>(0xf0 - y / 40);
        px[2] = static_cast<char>(0xf0 - x / 60);
      }
    }
  }
  return dib + data;
}

std::string dibFromImage(const QImage &source)
{
  const auto image = source.convertToFormat(QImage::Format_BGR888);
  auto dib = header(40, image.width(), image.height(), 24, kBiRgb);
  const auto stride = strideOf(image.width(), 24);
  std::string data(stride * image.height(), '\0');
  for (int y = 0; y < image.height(); ++y) {
    std::memcpy(
        data.data() + static_cast<size_t>(image.height() - 1 - y) * stride, image.constScanLine(y),
        static_cast<size_t>(image.width()) * 3
    );
  }
  return dib + data;
}

uint32_t wireFormatAt(const std::string &wire, size_t index)
{
  // skip count, then index entries of (format, size, data)
  size_t offset = 4;
  for (size_t i = 0; i < index; ++i) {
    offset += 8 + qFromBigEndian<quint32>(wire.data() + offset + 4);
  }
  return qFromBigEndian<quint32>(wire.data() + offset);
}

} // namespace

void ClipboardBitmapCodecTests::initTestCase()
{
  m_log.setFilter(LogLevel::Level::Debug);
}

void ClipboardBitmapCodecTests::roundTripWindows24BottomUp()
{
  // odd width forces row padding
  const auto dib = header(40, 37, 19, 24, kBiRgb) + pixels(37, 19, 24, 1);
  const auto payload = encodeDibAsPng(dib);
  QVERIFY(payload.has_value());
  const auto decoded = decodePngToDib(*payload);
  QVERIFY(decoded.has_value());
  QVERIFY(*decoded == dib);
}

void ClipboardBitmapCodecTests::roundTripMacV5AlphaTopDown()
{
  // random alpha includes fully transparent pixels whose colour must survive
  const auto dib = macV5Dib(41, -23);
  const auto payload = encodeDibAsPng(dib);
  QVERIFY(payload.has_value());
  const auto decoded = decodePngToDib(*payload);
  QVERIFY(decoded.has_value());
  QVERIFY(*decoded == dib);
}

void ClipboardBitmapCodecTests::roundTripInfoHeaderBitfieldsWithTrailer()
{
  auto dib = header(40, 16, 9, 32, kBiBitfields) + std::string(12, '\0');
  put32(dib, 40, 0x00ff0000);
  put32(dib, 44, 0x0000ff00);
  put32(dib, 48, 0x000000ff);
  dib += pixels(16, 9, 32, 3) + std::string("embedded-profile-bytes");
  const auto payload = encodeDibAsPng(dib);
  QVERIFY(payload.has_value());
  const auto decoded = decodePngToDib(*payload);
  QVERIFY(decoded.has_value());
  QVERIFY(*decoded == dib);
}

void ClipboardBitmapCodecTests::encodedPngIsTheVisibleImage()
{
  // bottom-up: first stored row is the bottom of the picture
  auto dib = header(40, 2, 2, 24, kBiRgb);
  std::string rows(16, '\0');
  rows[0] = static_cast<char>(0xff); // bottom-left blue
  rows[8 + 5] = static_cast<char>(0xff); // top-right red
  dib += rows;
  const auto payload = encodeDibAsPng(dib);
  QVERIFY(payload.has_value());
  const auto png = payloadPng(*payload);
  QCOMPARE(png.size(), QSize(2, 2));
  QCOMPARE(png.pixelColor(0, 1), QColor(0, 0, 255));
  QCOMPARE(png.pixelColor(1, 0), QColor(255, 0, 0));
}

void ClipboardBitmapCodecTests::unsupportedLayoutsStayRaw()
{
  // 8bpp palette, RLE, 16bpp and truncated pixels keep the raw DIB path
  QVERIFY(!encodeDibAsPng(header(40, 4, 4, 8, kBiRgb) + std::string(1024 + 16, '\0')).has_value());
  QVERIFY(!encodeDibAsPng(header(40, 4, 4, 24, 1) + std::string(48, '\0')).has_value());
  QVERIFY(!encodeDibAsPng(header(40, 4, 4, 16, kBiRgb) + std::string(32, '\0')).has_value());
  QVERIFY(!encodeDibAsPng(header(40, 4, 4, 24, kBiRgb) + std::string(47, '\0')).has_value());
  QVERIFY(!encodeDibAsPng(std::string(12, '\0')).has_value());
}

void ClipboardBitmapCodecTests::decodeRejectsCorruptPayloads()
{
  const auto dib = header(40, 8, 8, 24, kBiRgb) + pixels(8, 8, 24, 5);
  const auto payload = *encodeDibAsPng(dib);

  QVERIFY(!decodePngToDib(std::string("XXXX") + payload.substr(4)).has_value());
  QVERIFY(!decodePngToDib(payload.substr(0, 10)).has_value());
  QVERIFY(!decodePngToDib(payload.substr(0, payload.size() - 20)).has_value());

  // header claims a different size than the PNG holds
  auto resized = payload;
  qToLittleEndian<quint32>(9, reinterpret_cast<uchar *>(resized.data()) + 8 + 4);
  QVERIFY(!decodePngToDib(resized).has_value());
}

void ClipboardBitmapCodecTests::transferReplacesBitmapAndKeepsText()
{
  const auto dib = macV5Dib(64, 48);
  Clipboard source;
  QVERIFY(source.open(0));
  source.empty();
  source.add(IClipboard::Format::Text, "screenshot");
  source.add(IClipboard::Format::Bitmap, dib);
  source.close();

  const auto raw = source.marshall();
  const auto wire = IClipboard::encodeForTransfer(raw);
  QCOMPARE(wireFormatAt(wire, 0), static_cast<uint32_t>(IClipboard::Format::Text));
  QCOMPARE(wireFormatAt(wire, 1), kWireFormatPngBitmap);

  Clipboard received;
  received.unmarshall(wire, 0);
  QVERIFY(received.open(0));
  QCOMPARE(received.get(IClipboard::Format::Text), std::string("screenshot"));
  QVERIFY(received.get(IClipboard::Format::Bitmap) == dib);
  received.close();
  QVERIFY(received.marshall() == raw);

  // a layout the codec does not handle travels unchanged
  Clipboard palette;
  QVERIFY(palette.open(0));
  palette.empty();
  palette.add(IClipboard::Format::Bitmap, header(40, 4, 4, 8, kBiRgb) + std::string(1024 + 16, '\0'));
  palette.close();
  QVERIFY(IClipboard::encodeForTransfer(palette.marshall()) == palette.marshall());
}

void ClipboardBitmapCodecTests::legacyRawBitmapStillUnmarshalls()
{
  // peers without the PNG form still send format 2 raw DIBs
  const auto dib = header(40, 5, 3, 24, kBiRgb) + pixels(5, 3, 24, 9);
  Clipboard source;
  QVERIFY(source.open(0));
  source.empty();
  source.add(IClipboard::Format::Bitmap, dib);
  source.close();

  Clipboard received;
  received.unmarshall(source.marshall(), 0);
  QVERIFY(received.open(0));
  QVERIFY(received.get(IClipboard::Format::Bitmap) == dib);
  received.close();
}

void ClipboardBitmapCodecTests::screenshot4kShrinksAndEncodesQuickly()
{
  // DESKFLOW_CLIPBOARD_SAMPLE may name a real screenshot to measure instead
  std::string dib;
  const auto sample = qEnvironmentVariable("DESKFLOW_CLIPBOARD_SAMPLE");
  if (!sample.isEmpty()) {
    const QImage image(sample);
    QVERIFY2(!image.isNull(), qPrintable(sample));
    dib = dibFromImage(image);
  } else {
    dib = screenshotLikeDib(3840, 2160);
  }

  QElapsedTimer timer;
  timer.start();
  const auto payload = encodeDibAsPng(dib);
  const auto encodeMs = timer.elapsed();
  QVERIFY(payload.has_value());
  timer.restart();
  const auto decoded = decodePngToDib(*payload);
  const auto decodeMs = timer.elapsed();
  QVERIFY(decoded.has_value());
  QVERIFY(*decoded == dib);

  qInfo(
      "%s: raw %zu bytes -> png %zu bytes (%.1fx), encode %lld ms, decode %lld ms",
      sample.isEmpty() ? "synthetic 3840x2160" : qPrintable(sample), dib.size(), payload->size(),
      static_cast<double>(dib.size()) / static_cast<double>(payload->size()), encodeMs, decodeMs
  );
  QVERIFY(payload->size() * 5 < dib.size());
  QVERIFY2(encodeMs < 2000, "4K encode must not stall input for seconds");
}

QTEST_MAIN(ClipboardBitmapCodecTests)
