#include <QtTest>
#include "NativeBridge.h"

// NATIVE_DLL and FAKE_ABI_DLL are absolute paths from CMakeLists.txt.
class NativeBridgeTests : public QObject {
    Q_OBJECT
private slots:
    void loadsAndExchangesData() {
        NativeBridge bridge;
        QVERIFY2(bridge.load(QStringLiteral(NATIVE_DLL)), qPrintable(bridge.errorString()));
        QVERIFY(bridge.isLoaded());
        QCOMPARE(bridge.version(), QStringLiteral("0.1.0"));

        const QByteArray data(1 << 20, '\xff');
        quint64 sum = 0;
        QVERIFY(bridge.sumBytes(data, &sum));
        QCOMPARE(sum, quint64(255) * quint64(data.size()));
        QVERIFY(bridge.sumBytes(QByteArrayView(), &sum));
        QCOMPARE(sum, quint64(0));
        QVERIFY(!bridge.sumBytes(data, nullptr));
    }

    void rejectsUnusableLibraries_data() {
        QTest::addColumn<QString>("path");
        QTest::addColumn<QString>("reason");
        QTest::newRow("missing") << QStringLiteral(NATIVE_DLL ".absent") << QStringLiteral("not found");
        QTest::newRow("relative") << QStringLiteral("motiva_native.dll") << QStringLiteral("not found");
        QTest::newRow("other abi") << QStringLiteral(FAKE_ABI_DLL) << QStringLiteral("ABI version 999");
    }

    void rejectsUnusableLibraries() {
        QFETCH(QString, path);
        QFETCH(QString, reason);
        NativeBridge bridge;
        QVERIFY(!bridge.load(path));
        QVERIFY(!bridge.isLoaded());
        QVERIFY2(bridge.errorString().contains(reason), qPrintable(bridge.errorString()));
        quint64 sum = 0;
        QVERIFY(!bridge.sumBytes(QByteArrayView("x"), &sum));
    }

    void failedReloadDropsTheLibrary() {
        NativeBridge bridge;
        QVERIFY(bridge.load(QStringLiteral(NATIVE_DLL)));
        QVERIFY(!bridge.load(QStringLiteral(FAKE_ABI_DLL)));
        QVERIFY(!bridge.isLoaded());
        QVERIFY(bridge.version().isEmpty());
    }
};

QTEST_GUILESS_MAIN(NativeBridgeTests)
#include "NativeBridgeTests.moc"
