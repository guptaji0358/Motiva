// M06-T05 upgrade drill: an older-schema layout file in a temp folder, loaded through
// WorkspaceRecoveryManager.
//
// kLayoutSchemaVersion is 1 and no earlier schema has ever existed, and production code registers no
// migration. The "schema 0" format and its migration below are therefore SYNTHETIC and test-only:
// these tests exercise the migration hook and what happens to the files around it. They say nothing
// about a real v0 -> v1 translation.
//
// Gaps against new-feature/PERSISTENCE_AND_RECOVERY.md section 7 are kept as QEXPECT_FAIL, so each
// one turns into an XPASS as soon as it is fixed.

#include "workspace/LayoutPersistence.h"
#include "workspace/WorkspaceRecoveryManager.h"

#include <QtTest>

#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

// Built by hand, not with serializeLayout: different field names and item shape from v1.
QByteArray schemaZeroFile(const LayoutSnapshot& s)
{
    QJsonArray icons;
    for (const LayoutItem& item : s.items) {
        icons.append(QJsonObject{{QStringLiteral("name"), QString::fromStdString(item.key)},
                                 {QStringLiteral("pos"), QJsonArray{item.position.x, item.position.y}}});
    }
    const QJsonObject body{{QStringLiteral("icons"), icons}, {QStringLiteral("schemaVersion"), 0}};
    const QByteArray sum = QCryptographicHash::hash(QJsonDocument(body).toJson(QJsonDocument::Compact),
                                                    QCryptographicHash::Sha256).toHex();
    return QJsonDocument(QJsonObject{{QStringLiteral("body"), body},
                                     {QStringLiteral("checksum"), QString::fromLatin1(sum)}})
        .toJson(QJsonDocument::Indented);
}

bool migrateFromZero(const QByteArray& raw, LayoutSnapshot& out)
{
    const QJsonValue icons = QJsonDocument::fromJson(raw).object()
                                 .value(QStringLiteral("body")).toObject().value(QStringLiteral("icons"));
    if (!icons.isArray()) {
        return false;
    }
    LayoutSnapshot result;
    for (const QJsonValue& v : icons.toArray()) {
        const QJsonArray pos = v.toObject().value(QStringLiteral("pos")).toArray();
        if (pos.size() != 2) {
            return false;
        }
        result.items.push_back(LayoutItem{v.toObject().value(QStringLiteral("name")).toString().toStdString(),
                                          WorkspacePoint{pos[0].toInt(), pos[1].toInt()}});
    }
    out = std::move(result);
    return true;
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
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool writeAll(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(bytes) == bytes.size();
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
                          QDir(m_mgr->backupDir()).filePath(QStringLiteral("layout-20260101-000000-000.json"))));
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
    m_mgr->setMigration(-1, [&called](const QByteArray&, LayoutSnapshot&) { return called = true; });
    const RecoveryLoadResult r = m_mgr->load();
    QVERIFY(!called);
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Empty));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
}

void WorkspaceUpgradeDrillTests::failingHookQuarantinesExactBytes()
{
    bool called = false;
    m_mgr->setMigration(0, [&called](const QByteArray&, LayoutSnapshot&) {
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
    const QString path = QDir(m_mgr->backupDir()).filePath(QStringLiteral("pre-migrate-v0.json"));
    QEXPECT_FAIL("", "GAP: section 7 pre-migrate-vN.json backup is not implemented", Abort);
    QVERIFY(QFile::exists(path));
    QCOMPARE(readAll(path), m_old);
}

void WorkspaceUpgradeDrillTests::originalBytesSurviveMigrateThenSave()
{
    m_mgr->setMigration(0, migrateFromZero);
    const RecoveryLoadResult r = m_mgr->load();
    QVERIFY(anyFileHolds(m_dir->path(), m_old));
    QCOMPARE(static_cast<int>(m_mgr->save(r.snapshot)), static_cast<int>(SaveStatus::Ok));
    QEXPECT_FAIL("", "GAP: first save after a migration destroys the only copy of the old file", Abort);
    QVERIFY(anyFileHolds(m_dir->path(), m_old));
}

void WorkspaceUpgradeDrillTests::invalidMigrationResultIsNotAccepted()
{
    m_mgr->setMigration(0, [](const QByteArray&, LayoutSnapshot& out) {
        out.items = {LayoutItem{"same", WorkspacePoint{1, 1}}, LayoutItem{"same", WorkspacePoint{2, 2}}};
        return true;
    });
    const RecoveryLoadResult r = m_mgr->load();
    QEXPECT_FAIL("", "GAP: hook output is not validated, duplicate keys are returned as Current", Abort);
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Empty));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
}

void WorkspaceUpgradeDrillTests::saveOfInvalidMigrationResultKeepsCurrentFile()
{
    LayoutSnapshot invalid;
    invalid.items = {LayoutItem{"same", WorkspacePoint{1, 1}}, LayoutItem{"same", WorkspacePoint{2, 2}}};
    QVERIFY(m_mgr->save(invalid) != SaveStatus::Ok);
    QEXPECT_FAIL("", "GAP: save() verifies only after the swap, so a CommitError has already replaced current", Abort);
    QCOMPARE(readAll(m_mgr->currentPath()), m_old);
}

QTEST_APPLESS_MAIN(WorkspaceUpgradeDrillTests)
#include "WorkspaceUpgradeDrillTests.moc"
