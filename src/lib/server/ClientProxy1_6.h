/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2015 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/ClipboardChunk.h"
#include "server/ClientProxy1_5.h"

#include <string>
#ifdef _WIN32
#include "deskflow/ClipboardTransfer.h"
#endif

class Server;
class IEventQueue;

//! Proxy for client implementing protocol version 1.6
class ClientProxy1_6 : public ClientProxy1_5
{
public:
  ClientProxy1_6(const std::string &name, deskflow::IStream *adoptedStream, Server *server, IEventQueue *events);
  ~ClientProxy1_6() override;

  void setClipboard(ClipboardID id, const IClipboard *clipboard) override;
  bool recvClipboard() override;
#ifdef _WIN32
  void setOptions(const OptionsList &options) override;
  bool parseMessage(const uint8_t *code) override;
  bool backgroundClipboard() const override { return m_transfer != nullptr; }
  void sendBackgroundClipboard() override { m_transfer->leave(); }

private:
  uint32_t m_offer = 0;
  std::unique_ptr<deskflow::clipboard::Transfer> m_transfer;
#endif

private:
  IEventQueue *m_events;
  std::string m_clipboardDataCached;
  ClipboardChunkAssemblyState m_clipboardChunkState;
};
