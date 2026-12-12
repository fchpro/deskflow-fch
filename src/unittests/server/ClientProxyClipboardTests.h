/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/Log.h"

#include <QTest>

class ClientProxyClipboardTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void bitmapIsSentCompressed();
  void selectionMatchingClipboardIsNotResent();
  void differentSelectionIsSent();

private:
  Log m_log;
};
