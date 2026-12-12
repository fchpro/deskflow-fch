/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/Log.h"

#include <QTest>

class ClipboardBitmapCodecTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void roundTripWindows24BottomUp();
  void roundTripMacV5AlphaTopDown();
  void roundTripInfoHeaderBitfieldsWithTrailer();
  void encodedPngIsTheVisibleImage();
  void unsupportedLayoutsStayRaw();
  void decodeRejectsCorruptPayloads();
  void transferReplacesBitmapAndKeepsText();
  void legacyRawBitmapStillUnmarshalls();
  void screenshot4kShrinksAndEncodesQuickly();

private:
  Log m_log;
};
