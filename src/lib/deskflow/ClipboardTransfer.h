/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QThreadPool>
#include <atomic>
#include <memory>
#include <string>

class IEventQueue;
class QTemporaryDir;

namespace deskflow {
class IStream;

namespace clipboard {

// One instance per negotiated input connection. Only the input thread writes
// protocol messages. Native clipboard work and disk I/O run on a serial worker.
class Transfer
{
public:
  Transfer(IEventQueue *events, IStream *stream, size_t limit);
  ~Transfer();

  void leave();
  bool receive(const uint8_t *code);
  static bool matches(const uint8_t *code);

private:
  void pump();
  void publish(std::string payload, uint64_t expected, uint64_t ticket);

  IEventQueue *m_events;
  IStream *m_stream;
  const size_t m_limit;
  QThreadPool m_worker;
  std::unique_ptr<QTemporaryDir> m_staged;
  std::atomic<uint64_t> m_seen;
  std::atomic<uint64_t> m_ticket{0};
  uint32_t m_serial = 0;
  std::string m_output;
  size_t m_sent = 0;
  size_t m_acked = 0;
  uint32_t m_incoming = 0;
  size_t m_size = 0;
  uint64_t m_expected = 0;
  uint64_t m_incomingTicket = 0;
  std::string m_input;
};

} // namespace clipboard
} // namespace deskflow
