#include "workspace/LayoutPersistence.h"
#include "workspace/WorkspaceRecoveryManager.h"

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace motiva::workspace;

namespace {

LayoutSnapshot snapshotWith(const std::string& key, int x)
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{key, WorkspacePoint{x, 1}});
    return s;
}

QByteArray readAll(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return f.readAll();
}

void writeAll(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(f.write(bytes), bytes.size());
}

int countFiles(const QString& dir, const QString& nameFilter)
{
    return QDir(dir).entryList(QStringList{nameFilter}, QDir::Files).size();
}

} // namespace

class WorkspaceRecoveryTests : public QObject {
    Q_OBJECT
private slots:
    void corruptCurrentIsQuarantinedAndLastKnownGoodUsed();
    void rotationKeepsExactlyTen();
    void lastKnownGoodNotUpdatedOnFailedSave();
    void quarantineCopyExistsBeforeBadFileReplaced();
    void fallsBackToNewestValidBackup();
    void emptyWithWarningWhenNothingValid();
    void missingFilesStartEmptyWithoutQuarantine();
    void migrationHookRescuesOldSchema();
    void oldSchemaWithoutMigrationIsQuarantined();
    void quarantineIsNeverDeletedAutomatically();
};

void WorkspaceRecoveryTests::corruptCurrentIsQuarantinedAndLastKnownGoodUsed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    QCOMPARE(mgr.save(snapshotWith("a", 1)), SaveStatus::Ok);
    QCOMPARE(mgr.save(snapshotWith("b", 2)), SaveStatus::Ok); // LKG is now "b"

    const QByteArray garbage = QByteArrayLiteral("{\"body\": truncated");
    writeAll(mgr.currentPath(), garbage);

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::LastKnownGood);
    QCOMPARE(r.snapshot.items.size(), std::size_t(1));
    QCOMPARE(r.snapshot.items[0].key, std::string("b"));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
    QCOMPARE(readAll(r.quarantined[0]), garbage);
}

void WorkspaceRecoveryTests::rotationKeepsExactlyTen()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    for (int i = 0; i < 13; ++i) {
        QCOMPARE(mgr.save(snapshotWith("k", i)), SaveStatus::Ok);
    }
    QCOMPARE(countFiles(mgr.backupDir(), QStringLiteral("layout-*.json")), kKeepBackups);
    QCOMPARE(kKeepBackups, 10);
}

void WorkspaceRecoveryTests::lastKnownGoodNotUpdatedOnFailedSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    QCOMPARE(mgr.save(snapshotWith("good", 1)), SaveStatus::Ok);
    const QByteArray lkgBefore = readAll(mgr.lastKnownGoodPath());
    QVERIFY(!lkgBefore.isEmpty());
    const int backupsBefore = countFiles(mgr.backupDir(), QStringLiteral("layout-*.json"));

    QCOMPARE(mgr.save(snapshotWith("bad", 2), SaveFault::AfterTempWrite), SaveStatus::InjectedFault);
    QCOMPARE(mgr.save(snapshotWith("bad", 2), SaveFault::DuringSwap), SaveStatus::InjectedFault);

    QCOMPARE(readAll(mgr.lastKnownGoodPath()), lkgBefore);
    QCOMPARE(countFiles(mgr.backupDir(), QStringLiteral("layout-*.json")), backupsBefore);

    LayoutSnapshot cur;
    QCOMPARE(loadLayoutFile(mgr.currentPath(), cur), LoadStatus::Ok);
    QCOMPARE(cur.items[0].key, std::string("good"));
}

void WorkspaceRecoveryTests::quarantineCopyExistsBeforeBadFileReplaced()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    // No last-known-good yet: a corrupt current forces the load to quarantine it.
    const QByteArray corrupt = QByteArrayLiteral("not json at all");
    writeAll(mgr.currentPath(), corrupt);

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Empty);
    QCOMPARE(r.quarantined.size(), std::size_t(1));
    QVERIFY(QFile::exists(r.quarantined[0]));
    QCOMPARE(readAll(r.quarantined[0]), corrupt);

    // Now the bad file is replaced by a save. The quarantine copy must still hold the original bytes.
    QCOMPARE(mgr.save(snapshotWith("fresh", 3)), SaveStatus::Ok);
    QCOMPARE(readAll(r.quarantined[0]), corrupt);
    QVERIFY(readAll(mgr.currentPath()) != corrupt);
}

void WorkspaceRecoveryTests::fallsBackToNewestValidBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    QCOMPARE(mgr.save(snapshotWith("first", 1)), SaveStatus::Ok);
    QCOMPARE(mgr.save(snapshotWith("second", 2)), SaveStatus::Ok);

    // Corrupt both current and last-known-good; a backup must be used.
    writeAll(mgr.currentPath(), QByteArrayLiteral("xx"));
    writeAll(mgr.lastKnownGoodPath(), QByteArrayLiteral("yy"));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Backup);
    QVERIFY(!r.snapshot.items.empty());
    QCOMPARE(r.quarantined.size(), std::size_t(2));
}

void WorkspaceRecoveryTests::emptyWithWarningWhenNothingValid()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    writeAll(mgr.currentPath(), QByteArrayLiteral("bad"));
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Empty);
    QVERIFY(r.snapshot.items.empty());
    QVERIFY(!r.warnings.empty());
}

void WorkspaceRecoveryTests::missingFilesStartEmptyWithoutQuarantine()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Empty);
    QVERIFY(r.quarantined.empty());
    QVERIFY(!QDir(mgr.quarantineDir()).exists());
}

void WorkspaceRecoveryTests::migrationHookRescuesOldSchema()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    // Write a valid-checksum file at schema 0 (below kLayoutSchemaVersion) by hand.
    LayoutSnapshot old = snapshotWith("old", 4);
    old.schemaVersion = 0;
    QVERIFY(!serializeLayout(old).isEmpty());
    writeAll(mgr.currentPath(), serializeLayout(old));

    bool called = false;
    mgr.setMigration(0, [&called](const QByteArray& raw, LayoutSnapshot& s) {
        called = !raw.isEmpty();
        s = snapshotWith("old", 4); // a real hook would translate `raw` here
        s.schemaVersion = kLayoutSchemaVersion;
        return true;
    });

    const RecoveryLoadResult r = mgr.load();
    QVERIFY(called);
    QCOMPARE(r.source, LoadSource::Current);
    QCOMPARE(r.snapshot.items[0].key, std::string("old"));
    QVERIFY(r.quarantined.empty());
}

void WorkspaceRecoveryTests::oldSchemaWithoutMigrationIsQuarantined()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    LayoutSnapshot old = snapshotWith("old", 4);
    old.schemaVersion = 0;
    writeAll(mgr.currentPath(), serializeLayout(old));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Empty);
    QCOMPARE(r.quarantined.size(), std::size_t(1));
}

void WorkspaceRecoveryTests::quarantineIsNeverDeletedAutomatically()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());

    QCOMPARE(mgr.save(snapshotWith("a", 1)), SaveStatus::Ok);
    for (int i = 0; i < 12; ++i) {
        writeAll(mgr.currentPath(), QByteArrayLiteral("corrupt"));
        (void)mgr.load();
        QCOMPARE(mgr.save(snapshotWith("a", i)), SaveStatus::Ok);
    }
    QCOMPARE(countFiles(mgr.quarantineDir(), QStringLiteral("layout-*.corrupt")), 12);
    QCOMPARE(countFiles(mgr.backupDir(), QStringLiteral("layout-*.json")), kKeepBackups);
}

QTEST_APPLESS_MAIN(WorkspaceRecoveryTests)
#include "WorkspaceRecoveryTests.moc"
