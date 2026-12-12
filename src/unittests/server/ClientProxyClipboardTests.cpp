/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ClientProxyClipboardTests.h"

#include "../deskflow/MockEventQueue.h"
#include "base/Event.h"
#include "deskflow/Clipboard.h"
#include "deskflow/ClipboardChunk.h"
#include "io/IStream.h"
#include "server/ClientProxy1_6.h"

#include <QtEndian>

#include <map>
#include <vector>

namespace {

class NullStream : public deskflow::IStream
{
public:
  void close() override
  {
  }
  uint32_t read(void *, uint32_t) override
  {
    return 0;
  }
  void write(const void *, uint32_t) override
  {
  }
  void flush() override
  {
  }
  void shutdownInput() override
  {
  }
  void shutdownOutput() override
  {
  }
  void *getEventTarget() const override
  {
    return const_cast<NullStream *>(this);
  }
  bool isReady() const override
  {
    return false;
  }
  uint32_t getSize() const override
  {
    return 0;
  }
};

class ChunkRecorder : public MockEventQueue
{
public:
  ~ChunkRecorder() override
  {
    for (const auto &event : m_events) {
      Event::deleteData(event);
    }
  }

  void addEvent(Event &&event) override
  {
    m_events.emplace_back(std::move(event));
  }

  // reassembled payload per clipboard id, in send order
  std::vector<std::pair<int, std::string>> transfers() const
  {
    std::vector<std::pair<int, std::string>> result;
    for (const auto &event : m_events) {
      if (event.getType() != EventTypes::ClipboardSending) {
        continue;
      }
      const auto *chunk = static_cast<const ClipboardChunk *>(event.getDataObject());
      const char *raw = chunk->m_chunk;
      const int id = raw[0];
      const char mark = raw[5];
      if (mark == ChunkType::DataStart) {
        result.emplace_back(id, std::string());
      } else if (mark == ChunkType::DataChunk) {
        result.back().second.append(raw + 6, chunk->m_dataSize);
      }
    }
    return result;
  }

private:
  std::vector<Event> m_events;
};

Server *undereferenceableServer()
{
  // setClipboard must not call through to the server
  return reinterpret_cast<Server *>(0x1);
}

std::string screenshotDib()
{
  constexpr int width = 320;
  constexpr int height = 200;
  std::string dib(40, '\0');
  auto *h = reinterpret_cast<uchar *>(dib.data());
  qToLittleEndian<quint32>(40, h);
  qToLittleEndian<qint32>(width, h + 4);
  qToLittleEndian<qint32>(height, h + 8);
  qToLittleEndian<quint16>(1, h + 12);
  qToLittleEndian<quint16>(24, h + 14);
  std::string rows(static_cast<size_t>(width) * 3 * height, static_cast<char>(0xee));
  return dib + rows;
}

void fill(Clipboard &clipboard, const std::string &text, const std::string &bitmap)
{
  clipboard.open(0);
  clipboard.empty();
  clipboard.add(IClipboard::Format::Text, text);
  if (!bitmap.empty()) {
    clipboard.add(IClipboard::Format::Bitmap, bitmap);
  }
  clipboard.close();
}

} // namespace

void ClientProxyClipboardTests::initTestCase()
{
  m_log.setFilter(LogLevel::Level::Debug);
}

void ClientProxyClipboardTests::bitmapIsSentCompressed()
{
  ChunkRecorder events;
  ClientProxy1_6 proxy("mac", new NullStream, undereferenceableServer(), &events);
  Clipboard clipboard;
  fill(clipboard, "shot", screenshotDib());

  proxy.setClipboard(kClipboardClipboard, &clipboard);

  const auto transfers = events.transfers();
  QCOMPARE(transfers.size(), static_cast<size_t>(1));
  QVERIFY(transfers[0].second.size() * 20 < clipboard.marshall().size());
  Clipboard received;
  received.unmarshall(transfers[0].second, 0);
  QVERIFY(received.marshall() == clipboard.marshall());
}

void ClientProxyClipboardTests::selectionMatchingClipboardIsNotResent()
{
  ChunkRecorder events;
  ClientProxy1_6 proxy("mac", new NullStream, undereferenceableServer(), &events);
  Clipboard clipboard;
  fill(clipboard, "shot", screenshotDib());

  proxy.setClipboard(kClipboardClipboard, &clipboard);
  proxy.setClipboard(kClipboardSelection, &clipboard);

  const auto transfers = events.transfers();
  QCOMPARE(transfers.size(), static_cast<size_t>(1));
  QCOMPARE(transfers[0].first, static_cast<int>(kClipboardClipboard));
}

void ClientProxyClipboardTests::differentSelectionIsSent()
{
  ChunkRecorder events;
  ClientProxy1_6 proxy("linux", new NullStream, undereferenceableServer(), &events);
  Clipboard clipboard;
  fill(clipboard, "copied", screenshotDib());
  Clipboard selection;
  fill(selection, "selected", "");

  proxy.setClipboard(kClipboardClipboard, &clipboard);
  proxy.setClipboard(kClipboardSelection, &selection);

  const auto transfers = events.transfers();
  QCOMPARE(transfers.size(), static_cast<size_t>(2));
  QCOMPARE(transfers[1].first, static_cast<int>(kClipboardSelection));
  Clipboard received;
  received.unmarshall(transfers[1].second, 0);
  QVERIFY(received.marshall() == selection.marshall());
}

QTEST_MAIN(ClientProxyClipboardTests)
