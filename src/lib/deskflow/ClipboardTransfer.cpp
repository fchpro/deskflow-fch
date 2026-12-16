/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/ClipboardTransfer.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "deskflow/Clipboard.h"
#include "deskflow/ClipboardFiles.h"
#include "deskflow/NativeClipboard.h"
#include "deskflow/ProtocolUtil.h"

#include <QDir>
#include <cstring>

namespace deskflow::clipboard {
namespace {

constexpr char beginMessage[] = "BCBG%4i";
constexpr char dataMessage[] = "BCDT%4i%4i%s";
constexpr char ackMessage[] = "BCAK%4i%4i";
constexpr size_t chunk = 12 * 1024;
constexpr size_t window = 2 * chunk;
std::atomic<uint32_t> nextSerial{0};

struct Prepared : EventData {
  uint32_t serial = 0;
  std::string payload;
};

std::string capture(size_t limit)
{
#ifdef __APPLE__
  // Prefer the original screenshot, including its display colour profile.
  if (auto png = nativePng(); !png.empty())
    return "P" + std::move(png);
#endif
  Clipboard contents;
  QStringList paths;
  if (!readNative(contents, paths))
    return {};
  if (!paths.isEmpty()) {
    auto files = packFiles(paths, limit - 1);
    if (files.empty())
      return {};
    return "F" + std::move(files);
  }
  const auto raw = contents.marshall();
  if (raw.size() <= 4 || raw.size() >= limit)
    return {};
  return "C" + IClipboard::encodeForTransfer(raw);
}

} // namespace

Transfer::Transfer(IEventQueue *events, IStream *stream, size_t limit) :
    m_events(events), m_stream(stream), m_limit(std::min<size_t>(limit, UINT32_MAX)), m_seen(revision())
{
  m_worker.setMaxThreadCount(1);
  m_events->addHandler(EventTypes::ClipboardPrepared, this, [this](const Event &event) {
    auto *result = static_cast<Prepared *>(event.getDataObject());
    if (result->serial != m_serial)
      return;
    m_output = std::move(result->payload);
    m_sent = m_acked = 0;
    LOG_INFO("background clipboard sending %zu bytes", m_output.size());
    pump();
  });
  LOG_INFO("background clipboard connected, limit %zu bytes", m_limit);
}

Transfer::~Transfer()
{
  ++m_ticket;
  m_worker.clear();
  m_worker.waitForDone();
  m_events->removeHandler(EventTypes::ClipboardPrepared, this);
}

void Transfer::leave()
{
  const auto version = revision();
  if (version == m_seen || !m_limit)
    return;
  m_seen = version;
  const auto ticket = ++m_ticket;
  m_serial = ++nextSerial;
  m_output.clear();
  // Snapshot the destination revision before any slow work starts.
  ProtocolUtil::writef(m_stream, beginMessage, m_serial);
  m_worker.start([this, version, ticket, serial = m_serial] {
    if (ticket != m_ticket || revision() != version)
      return;
    auto payload = capture(m_limit);
    if (payload.empty() || payload.size() > m_limit) {
      LOG_WARN("background clipboard empty, unsupported or exceeds limit");
      return;
    }
    if (ticket != m_ticket || revision() != version)
      return;
    auto *result = new Prepared;
    result->serial = serial;
    result->payload = std::move(payload);
    m_events->addEvent(Event(EventTypes::ClipboardPrepared, this, result));
  });
}

void Transfer::pump()
{
  while (m_sent < m_output.size() && m_sent - m_acked < window) {
    auto bytes = m_output.substr(m_sent, chunk);
    ProtocolUtil::writef(m_stream, dataMessage, m_serial, uint32_t(m_output.size()), &bytes);
    m_sent += bytes.size();
  }
}

bool Transfer::matches(const uint8_t *code)
{
  return !memcmp(code, beginMessage, 4) || !memcmp(code, dataMessage, 4) || !memcmp(code, ackMessage, 4);
}

bool Transfer::receive(const uint8_t *code)
{
  uint32_t serial = 0, size = 0;
  if (!memcmp(code, beginMessage, 4)) {
    if (!ProtocolUtil::readf(m_stream, beginMessage + 4, &serial))
      return false;
    m_expected = revision();
    m_incoming = serial;
    m_size = 0;
    m_input.clear();
    m_incomingTicket = ++m_ticket;
    return true;
  }
  if (!memcmp(code, ackMessage, 4)) {
    if (!ProtocolUtil::readf(m_stream, ackMessage + 4, &serial, &size))
      return false;
    if (serial != m_serial)
      return true;
    if (size <= m_acked || size > m_sent)
      return false;
    m_acked = size;
    if (size == m_output.size()) {
      std::string().swap(m_output);
      LOG_INFO("background clipboard delivered %u bytes", size);
    } else {
      pump();
    }
    return true;
  }
  std::string bytes;
  if (!ProtocolUtil::readf(m_stream, dataMessage + 4, &serial, &size, &bytes) || !serial ||
      serial != m_incoming || size > m_limit || (m_size && m_size != size) ||
      bytes.empty() || bytes.size() > chunk || m_input.size() + bytes.size() > size)
    return false;
  if (!m_size) {
    m_size = size;
    m_input.reserve(size);
  }
  m_input += bytes;
  ProtocolUtil::writef(m_stream, ackMessage, serial, uint32_t(m_input.size()));
  if (m_input.size() == size) {
    m_incoming = 0;
    m_worker.start([this, data = std::move(m_input), expected = m_expected, ticket = m_incomingTicket]() mutable {
      publish(std::move(data), expected, ticket);
    });
  }
  return true;
}

void Transfer::publish(std::string payload, uint64_t expected, uint64_t ticket)
{
  if (ticket != m_ticket || revision() != expected)
    return;
  Clipboard contents;
  QStringList paths;
  std::string png;
  std::unique_ptr<QTemporaryDir> stage;
  if (payload.front() == 'F') {
    stage = std::make_unique<QTemporaryDir>(QDir::tempPath() + "/Deskflow-XXXXXX");
    paths = unpackFiles(std::string_view(payload).substr(1), *stage);
    if (paths.isEmpty()) {
      LOG_WARN("background clipboard rejected file list");
      return;
    }
#ifdef _WIN32
  } else if (payload.front() == 'P') {
    png = payload.substr(1);
    if (!loadPng(contents, png, m_limit))
      return;
#endif
  } else if (payload.front() == 'C' && payload.size() > 5) {
    IClipboard::unmarshall(&contents, std::string_view(payload).substr(1), 0, &png, m_limit);
    const auto raw = contents.marshall();
    if (raw.size() <= 4 || raw.size() >= m_limit)
      return;
  } else {
    return;
  }
  if (ticket != m_ticket || revision() != expected || !publishNative(contents, paths, png, expected)) {
    LOG_WARN("background clipboard changed or unavailable, discarding incoming transfer");
    return;
  }
  m_seen = revision();
  m_staged = std::move(stage);
  LOG_INFO("background clipboard published %zu bytes, %d files", payload.size(), int(paths.size()));
}

} // namespace deskflow::clipboard
