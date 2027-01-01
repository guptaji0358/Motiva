// M06-T05 upgrade drill: an older-schema layout file in a temp folder, loaded through
// WorkspaceRecoveryManager.
//
// kLayoutSchemaVersion is 1 and no earlier schema has ever existed, and production code registers no
// migration. The "schema 0" format and its migration below are therefore SYNTHETIC and test-only:
// these tests exercise the migration hook and what happens to the files around it. They say nothing
// about a real v0 -> v1 translation.
//
// Section 7 gaps (pre-migration backup, migration output validation) are implemented and checked
// directly; no expected failures remain.

#include "LayoutDbFixtures.h"
#include "workspace/LayoutPersistence.h"
#include "workspace/WorkspaceRecoveryManager.h"

#include <QtTest>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTemporaryDir>

using namespace motiva::workspace;

// Status enums are compared as int: workspace::toString() returns a string literal, QTest finds it by
// ADL and free()s the result, so a failing QCOMPARE on the enum itself corrupts the heap.

namespace {

constexpr int kItemCount = 50;

LayoutSnapshot expectedLayout()
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{"recycle bin", WorkspacePoint{0, 0}});
    s.items.push_back(LayoutItem{"r\xC3\xA9sum\xC3\xA9 \xE0\xA4\xA8\xE0\xA5\x8B\xE0\xA4\x9F.txt", WorkspacePoint{-1920, -240}});
    for (int i = static_cast<int>(s.items.size()); i < kItemCount; ++i) {
        s.items.push_back(LayoutItem{"file-" + std::to_string(i) + ".lnk", WorkspacePoint{i * 76, i * 3 - 40}});
    }
    return s;
}

// Built by hand, not with saveLayoutFile: different table and column names from v1.
QByteArray schemaZeroFile(const LayoutSnapshot& s)
{
    QStringList sql{QStringLiteral("PRAGMA application_id = %1").arg(kLayoutApplicationId),
                    QStringLiteral("CREATE TABLE icons(name TEXT, left_px INTEGER, top_px INTEGER)")};
    for (const LayoutItem& item : s.items) {
        sql << QStringLiteral("INSERT INTO icons VALUES('%1', %2, %3)")
                   .arg(QString::fromStdString(item.key)).arg(item.position.x).arg(item.position.y);
    }
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("zero.db"));
    return layoutfx::runSql(path, sql) ? layoutfx::readFile(path) : QByteArray();
}

bool migrateFromZero(const QString& copy, LayoutSnapshot& out)
{
    LayoutSnapshot result;
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("migrate-zero"));
        db.setDatabaseName(copy);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        QSqlQuery q(db.open() ? db : QSqlDatabase());
        ok = db.isOpen() && q.exec(QStringLiteral("SELECT name, left_px, top_px FROM icons ORDER BY rowid"));
        while (ok && q.next()) {
            result.items.push_back(LayoutItem{q.value(0).toString().toStdString(),
                                              WorkspacePoint{q.value(1).toInt(), q.value(2).toInt()}});
        }
    }
    QSqlDatabase::removeDatabase(QStringLiteral("migrate-zero"));
    if (ok) {
        out = std::move(result);
    }
    return ok;
}

bool sameItems(const LayoutSnapshot& a, const LayoutSnapshot& b)
{
    if (a.items.size() != b.items.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.items.size(); ++i) {
        if (a.items[i].key != b.items[i].key || !(a.items[i].position == b.items[i].position)) {
            return false;
        }
    }
    return true;
}

QByteArray readAll(const QString& path)
{
    return layoutfx::readFile(path);
}

bool writeAll(const QString& path, const QByteArray& bytes)
{
    return layoutfx::writeFile(path, bytes);
}

bool anyFileHolds(const QString& root, const QByteArray& bytes)
{
    QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        if (readAll(it.next()) == bytes) {
            return true;
        }
    }
    return false;
}

} // namespace

class WorkspaceUpgradeDrillTests : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();

    void fixtureIsRecognisedAsOlderSchema();
    void migratedDataMatchesEveryItem();
    void loadAloneLeavesOldFileByteIdentical();
    void savedResultReloadsAsCurrentSchemaWithoutHook();
    void interruptedSaveLeavesOldFileMigratable_data();
    void interruptedSaveLeavesOldFileMigratable();
    void oldLastKnownGoodIsMigrated();
    void oldBackupIsMigrated();
    void noHookQuarantinesExactBytes();
    void hookForAnotherVersionIsNotCalled();
    void failingHookQuarantinesExactBytes();

    // PERSISTENCE_AND_RECOVERY section 7 and related gaps.
    void preMigrationBackupIsPresent();
    void originalBytesSurviveMigrateThenSave();
    void invalidMigrationResultIsNotAccepted();
    void saveOfInvalidMigrationResultKeepsCurrentFile();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    std::unique_ptr<WorkspaceRecoveryManager> m_mgr;
    QByteArray m_old;
    LayoutSnapshot m_expected;
};

void WorkspaceUpgradeDrillTests::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_mgr = std::make_unique<WorkspaceRecoveryManager>(m_dir->path());
    m_expected = expectedLayout();
    m_old = schemaZeroFile(m_expected);
    QVERIFY(!m_old.isEmpty());
    QVERIFY(writeAll(m_mgr->currentPath(), m_old));
}

void WorkspaceUpgradeDrillTests::cleanup()
{
    m_mgr.reset();
    m_dir.reset();
}

void WorkspaceUpgradeDrillTests::fixtureIsRecognisedAsOlderSchema()
{
    // Guards the drill itself: a bad checksum would reach quarantine for the wrong reason.
    QCOMPARE(kLayoutSchemaVersion, 1);
    LayoutSnapshot s;
    QCOMPARE(static_cast<int>(loadLayoutFile(m_mgr->currentPath(), s)), static_cast<int>(LoadStatus::SchemaTooOld));
}

void WorkspaceUpgradeDrillTests::migratedDataMatchesEveryItem()
{
    m_mgr->setMigration(0, migrateFromZero);
    const RecoveryLoadResult r = m_mgr->load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Current));
    QCOMPARE(r.snapshot.schemaVersion, kLayoutSchemaVersion);
    QCOMPARE(r.snapshot.items.size(), std::size_t(kItemCount));
    QVERIFY(sameItems(r.snapshot, m_expected));
    QVERIFY(r.quarantined.empty());
    QCOMPARE(r.warnings.size(), std::size_t(1));
    QVERIFY(r.warnings[0].contains(QStringLiteral("from schema 0")));
}

void WorkspaceUpgradeDrillTests::loadAloneLeavesOldFileByteIdentical()
{
    m_mgr->setMigration(0, migrateFromZero);
    QCOMPARE(static_cast<int>(m_mgr->load().source), static_cast<int>(LoadSource::Current));
    QCOMPARE(static_cast<int>(m_mgr->load().source), static_cast<int>(LoadSource::Current));
    QCOMPARE(readAll(m_mgr->currentPath()), m_old);
}

void WorkspaceUpgradeDrillTests::savedResultReloadsAsCurrentSchemaWithoutHook()
{
    m_mgr->setMigration(0, migrateFromZero);
    QCOMPARE(static_cast<int>(m_mgr->save(m_mgr->load().snapshot)), static_cast<int>(SaveStatus::Ok));

    WorkspaceRecoveryManager fresh(m_dir->path()); // no migration registered
    const RecoveryLoadResult r = fresh.load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Current));
    QVERIFY(r.warnings.empty());
    QVERIFY(sameItems(r.snapshot, m_expected));
}

void WorkspaceUpgradeDrillTests::interruptedSaveLeavesOldFileMigratable_data()
{
    QTest::addColumn<int>("fault");
    QTest::newRow("torn temp write") << static_cast<int>(SaveFault::TornTempWrite);
    QTest::newRow("after temp write") << static_cast<int>(SaveFault::AfterTempWrite);
    QTest::newRow("during swap") << static_cast<int>(SaveFault::DuringSwap);
}

void WorkspaceUpgradeDrillTests::interruptedSaveLeavesOldFileMigratable()
{
    QFETCH(int, fault);
    m_mgr->setMigration(0, migrateFromZero);
    const RecoveryLoadResult first = m_mgr->load();
    QCOMPARE(static_cast<int>(m_mgr->save(first.snapshot, static_cast<SaveFault>(fault))), static_cast<int>(SaveStatus::InjectedFault));
    QCOMPARE(readAll(m_mgr->currentPath()), m_old);

    WorkspaceRecoveryManager nextStart(m_dir->path());
    nextStart.setMigration(0, migrateFromZero);
    const RecoveryLoadResult again = nextStart.load();
    QCOMPARE(static_cast<int>(again.source), static_cast<int>(LoadSource::Current));
    QVERIFY(sameItems(again.snapshot, m_expected));
}

void WorkspaceUpgradeDrillTests::oldLastKnownGoodIsMigrated()
{
    QVERIFY(QFile::rename(m_mgr->currentPath(), m_mgr->lastKnownGoodPath()));
    m_mgr->setMigration(0, migrateFromZero);
    const RecoveryLoadResult r = m_mgr->load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::LastKnownGood));
    QVERIFY(sameItems(r.snapshot, m_expected));
}

void WorkspaceUpgradeDrillTests::oldBackupIsMigrated()
{
    QVERIFY(QDir().mkpath(m_mgr->backupDir()));
    QVERIFY(QFile::rename(m_mgr->currentPath(),
                          QDir(m_mgr->backupDir()).filePath(QStringLiteral("layout-20260101-000000-000.db"))));
    m_mgr->setMigration(0, migrateFromZero);
    const RecoveryLoadResult r = m_mgr->load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Backup));
    QVERIFY(sameItems(r.snapshot, m_expected));
}

void WorkspaceUpgradeDrillTests::noHookQuarantinesExactBytes()
{
    const RecoveryLoadResult r = m_mgr->load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Empty));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
    QCOMPARE(readAll(r.quarantined[0]), m_old);
    QCOMPARE(readAll(m_mgr->currentPath()), m_old);
}

void WorkspaceUpgradeDrillTests::hookForAnotherVersionIsNotCalled()
{
    bool called = false;
    m_mgr->setMigration(-1, [&called](const QString&, LayoutSnapshot&) { return called = true; });
    const RecoveryLoadResult r = m_mgr->load();
    QVERIFY(!called);
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Empty));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
}

void WorkspaceUpgradeDrillTests::failingHookQuarantinesExactBytes()
{
    bool called = false;
    m_mgr->setMigration(0, [&called](const QString&, LayoutSnapshot&) {
        called = true;
        return false;
    });
    const RecoveryLoadResult r = m_mgr->load();
    QVERIFY(called);
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Empty));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
    QCOMPARE(readAll(r.quarantined[0]), m_old);
}

void WorkspaceUpgradeDrillTests::preMigrationBackupIsPresent()
{
    m_mgr->setMigration(0, migrateFromZero);
    QCOMPARE(static_cast<int>(m_mgr->load().source), static_cast<int>(LoadSource::Current));
    const QString path = QDir(m_mgr->backupDir()).filePath(QStringLiteral("pre-migrate-v0.db"));
    QVERIFY(QFile::exists(path));
    QCOMPARE(readAll(path), m_old);
}

void WorkspaceUpgradeDrillTests::originalBytesSurviveMigrateThenSave()
{
    m_mgr->setMigration(0, migrateFromZero);
    const RecoveryLoadResult r = m_mgr->load();
    QVERIFY(anyFileHolds(m_dir->path(), m_old));
    QCOMPARE(static_cast<int>(m_mgr->save(r.snapshot)), static_cast<int>(SaveStatus::Ok));
    QVERIFY(anyFileHolds(m_dir->path(), m_old));
}

void WorkspaceUpgradeDrillTests::invalidMigrationResultIsNotAccepted()
{
    m_mgr->setMigration(0, [](const QString&, LayoutSnapshot& out) {
        out.items = {LayoutItem{"same", WorkspacePoint{1, 1}}, LayoutItem{"same", WorkspacePoint{2, 2}}};
        return true;
    });
    const RecoveryLoadResult r = m_mgr->load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Empty));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
}

void WorkspaceUpgradeDrillTests::saveOfInvalidMigrationResultKeepsCurrentFile()
{
    LayoutSnapshot invalid;
    invalid.items = {LayoutItem{"same", WorkspacePoint{1, 1}}, LayoutItem{"same", WorkspacePoint{2, 2}}};
    QVERIFY(m_mgr->save(invalid) != SaveStatus::Ok);
    QCOMPARE(readAll(m_mgr->currentPath()), m_old);
}

QTEST_GUILESS_MAIN(WorkspaceUpgradeDrillTests)
#include "WorkspaceUpgradeDrillTests.moc"
