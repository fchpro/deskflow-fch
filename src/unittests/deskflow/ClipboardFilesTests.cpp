/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "deskflow/ClipboardFiles.h"

#include <QDir>
#include <QFile>
#include <QTest>
#include <QtEndian>

using namespace deskflow::clipboard;

class ClipboardFilesTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void roundTrip()
  {
    QTemporaryDir source, destination;
    QFile first(source.filePath(QString::fromUtf8("résumé 1.bin")));
    QFile second(source.filePath("empty.txt"));
    QVERIFY(first.open(QIODevice::WriteOnly));
    QCOMPARE(first.write("a\0b", 3), 3);
    first.close();
    QVERIFY(second.open(QIODevice::WriteOnly));
    second.close();
    QStringList paths{first.fileName(), second.fileName()};
    const auto data = packFiles(paths, 4096);
    QVERIFY(!data.empty());
    QVERIFY(data.find(source.path().toStdString()) == std::string::npos);
    QVERIFY(packFiles(paths, data.size() - 1).empty());
    QVERIFY(packFiles({source.path()}, 4096).empty());
    QVERIFY(packFiles({paths[0], paths[0]}, 4096).empty());
    const auto received = unpackFiles(data, destination);
    QCOMPARE(received.size(), 2);
    QCOMPARE(received[0], destination.filePath(QString::fromUtf8("résumé 1.bin")));
    QFile copy(received[0]);
    QVERIFY(copy.open(QIODevice::ReadOnly));
    QCOMPARE(copy.readAll(), QByteArray("a\0b", 3));
    QVERIFY(QFile::exists(received[1]));
    QCOMPARE(QFile(received[1]).size(), 0);
    QVERIFY(unpackFiles(data, destination).isEmpty());
  }

  void rejectsInvalidEntries()
  {
    QTemporaryDir destination;
    for (std::string name : {"..", "../file", "a\\b", "C:file", "NUL.txt", "aux", "bad.", "bad ", "\xff"}) {
      const auto length = qToBigEndian<uint32_t>(name.size());
      const auto payload = std::string(reinterpret_cast<const char *>(&length), 4) + name + std::string(4, 0);
      QVERIFY(unpackFiles(payload, destination).isEmpty());
    }
    QVERIFY(unpackFiles(std::string("\0\0\0\1x\0\0\0\2z", 10), destination).isEmpty());
    QVERIFY(destination.isValid());
    QVERIFY(QDir(destination.path()).isEmpty());
  }
};

QTEST_GUILESS_MAIN(ClipboardFilesTests)
#include "ClipboardFilesTests.moc"
