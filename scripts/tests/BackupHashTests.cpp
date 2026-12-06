#include <QCryptographicHash>
#include <QtTest>
#include "LocalBackupProvider.h"
#include "Sha256.h"

// Sha256 (Windows CNG) and the backup provider that uses it. Stored object
// names and recorded hashes predate Sha256, so QCryptographicHash is the
// reference throughout.
namespace {
QByteArray pattern(qsizetype size) {
    QByteArray data(size, Qt::Uninitialized);
    for (qsizetype i = 0; i < size; ++i) {
        data[i] = char(i * 31 + (i >> 8) + (i >> 17));
    }
    return data;
}

QByteArray reference(const QByteArray& data) {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256);
}

bool writeFile(const QString& path, const QByteArray& data) {
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(data) == data.size();
}

QByteArray readFile(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
} // namespace

class BackupHashTests : public QObject {
    Q_OBJECT
private slots:
    void knownVectors_data() {
        QTest::addColumn<QByteArray>("input");
        QTest::addColumn<QByteArray>("hex");
        QTest::newRow("empty") << QByteArray()
                               << QByteArray("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        QTest::newRow("abc") << QByteArray("abc")
                             << QByteArray("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
        QTest::newRow("million a") << QByteArray(1000000, 'a')
                                   << QByteArray("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    }

    void knownVectors() {
        QFETCH(QByteArray, input);
        QFETCH(QByteArray, hex);
        Sha256 hash;
        QVERIFY(hash.addData(input));
        QCOMPARE(hash.result().toHex(), hex);
    }

    void matchesQtAcrossChunking() {
        const QByteArray data = pattern(3 * 1024 * 1024 + 17);
        for (const qsizetype chunk : {qsizetype(63), qsizetype(64), qsizetype(65), qsizetype(4096), data.size()}) {
            Sha256 hash;
            for (qsizetype at = 0; at < data.size(); at += chunk) {
                QVERIFY(hash.addData(QByteArrayView(data).sliced(at, std::min(chunk, data.size() - at))));
            }
            QCOMPARE(hash.result(), reference(data));
        }
    }

    void resultIsFinal() {
        Sha256 hash;
        QVERIFY(hash.addData("abc"));
        const QByteArray first = hash.result();
        QVERIFY(!hash.addData("more"));
        QCOMPARE(hash.result(), first);
    }

    void storeAndRestore_data() {
        QTest::addColumn<qint64>("size");
        QTest::newRow("empty") << qint64(0);
        QTest::newRow("small") << qint64(1234);
        QTest::newRow("several chunks") << qint64(9 * 1024 * 1024 + 5); // chunk is 4 MiB
    }

    void storeAndRestore() {
        QFETCH(qint64, size);
        QTemporaryDir dir;
        const QByteArray data = pattern(size);
        const QString source = dir.filePath("clip.mp4");
        QVERIFY(writeFile(source, data));
        LocalBackupProvider provider(dir.filePath("backups"));
        std::atomic<bool> cancel{false};

        const BackupResult stored = provider.store(source, {}, {}, cancel);
        QVERIFY2(stored.ok, qPrintable(stored.error.message));
        const QString hex = QString::fromLatin1(reference(data).toHex());
        QCOMPARE(stored.object.hash, hex);
        QCOMPARE(stored.object.objectId, QStringLiteral("objects/%1/%2.mp4").arg(hex.left(2), hex));

        const QString target = dir.filePath("restored.mp4");
        const BackupResult restored = provider.restore(stored.object.objectId, target, hex, {}, {}, cancel);
        QVERIFY2(restored.ok, qPrintable(restored.error.message));
        QCOMPARE(readFile(target), data);
    }

    void damagedCopyIsRefused() {
        QTemporaryDir dir;
        const QByteArray data = pattern(100000);
        const QString source = dir.filePath("clip.mp4");
        QVERIFY(writeFile(source, data));
        LocalBackupProvider provider(dir.filePath("backups"));
        std::atomic<bool> cancel{false};
        const BackupResult stored = provider.store(source, {}, {}, cancel);
        QVERIFY(stored.ok);

        QByteArray damaged = data;
        damaged[500] = char(damaged[500] ^ 1); // same size, one bit
        QVERIFY(writeFile(provider.objectPath(stored.object.objectId), damaged));
        const QString target = dir.filePath("restored.mp4");
        const BackupResult restored = provider.restore(stored.object.objectId, target, stored.object.hash, {}, {}, cancel);
        QVERIFY(!restored.ok);
        QCOMPARE(restored.error.code, BackupError::Corrupted);
        QVERIFY(!QFileInfo::exists(target));
        QVERIFY(!QFileInfo::exists(target + QStringLiteral(".motiva-restore.partial")));
    }

    void cancelledStoreLeavesNothing() {
        QTemporaryDir dir;
        const QString source = dir.filePath("clip.mp4");
        QVERIFY(writeFile(source, pattern(1000)));
        LocalBackupProvider provider(dir.filePath("backups"));
        std::atomic<bool> cancel{true};
        const BackupResult stored = provider.store(source, {}, {}, cancel);
        QCOMPARE(stored.error.code, BackupError::Cancelled);
        QCOMPARE(provider.usedBytes(), qint64(0));
    }
};

QTEST_GUILESS_MAIN(BackupHashTests)
#include "BackupHashTests.moc"
