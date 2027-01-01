// M06-T02 corruption drill. Everything runs inside QTemporaryDir; no app data, no desktop, no shell.
// Defects F1-F5 found by the drill are fixed; their tests are named in
// new-feature/research/m06-t02-corruption.md.
#include "LayoutDbFixtures.h"
#include "workspace/LayoutPersistence.h"
#include "workspace/WorkspaceRecoveryManager.h"

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

using namespace motiva::workspace;

namespace {

LayoutSnapshot makeLayout(int offset)
{
    LayoutSnapshot s;
    for (int i = 0; i < 50; ++i) {
        s.items.push_back(LayoutItem{"item-" + std::to_string(i), WorkspacePoint{offset + i, offset + 2 * i}});
    }
    return s;
}

const LayoutSnapshot kOld = makeLayout(100);
const LayoutSnapshot kNew = makeLayout(5000);

bool same(const LayoutSnapshot& a, const LayoutSnapshot& b)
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

using layoutfx::altered;
using layoutfx::atSchema;
using layoutfx::layoutBytes;
using layoutfx::loadBytes;
using layoutfx::readFile;
using layoutfx::writeFile;

// Every file under root (relative path -> bytes), to assert that nothing at all changed.
QMap<QString, QByteArray> treeOf(const QString& root)
{
    QMap<QString, QByteArray> out;
    const QDir base(root);
    QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString p = it.next();
        out.insert(base.relativeFilePath(p), readFile(p));
    }
    return out;
}

#ifdef Q_OS_WIN
// Holds a real Win32 handle on a file. share = 0 is a fully exclusive lock.
class FileLock {
public:
    explicit FileLock(const QString& path, DWORD share = 0)
        : m_handle(CreateFileW(reinterpret_cast<const wchar_t*>(QDir::toNativeSeparators(path).utf16()),
                               GENERIC_READ, share, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr))
    {
    }
    ~FileLock() { release(); }
    bool held() const { return m_handle != INVALID_HANDLE_VALUE; }
    void release()
    {
        if (held()) {
            CloseHandle(m_handle);
            m_handle = INVALID_HANDLE_VALUE;
        }
    }

private:
    HANDLE m_handle;
};

// Denies "create file" and "create subfolder" on one folder (the read-only attribute on a
// Windows folder does not block writes). The deny entry is removed again by the destructor.
class DenyFolderWrites {
public:
    explicit DenyFolderWrites(const QString& dir)
        : m_dir(QDir::toNativeSeparators(dir))
    {
        m_applied = run({m_dir, QStringLiteral("/deny"), QStringLiteral("*S-1-1-0:(WD,AD)")});
    }
    ~DenyFolderWrites() { release(); }
    bool applied() const { return m_applied; }
    void release()
    {
        if (m_applied) {
            run({m_dir, QStringLiteral("/remove:d"), QStringLiteral("*S-1-1-0")});
            m_applied = false;
        }
    }

private:
    static bool run(const QStringList& args)
    {
        return QProcess::execute(QStringLiteral("icacls"), args) == 0;
    }
    QString m_dir;
    bool m_applied = false;
};
#endif

} // namespace

class WorkspaceCorruptionTests : public QObject {
    Q_OBJECT
private slots:
    // 1. truncated
    void everyTruncationIsRejected();
    void truncatedCurrentRecoversExactLayout_data();
    void truncatedCurrentRecoversExactLayout();
    void truncatedCurrentAndLkgRecoverFromBackup();
    void everyRecoveryPointTruncatedKeepsAllEvidence();
    // 2. flipped bytes
    void everySingleBitFlipIsRejectedOrHarmless();
    void flippedCurrentRecoversExactLayout_data();
    void flippedCurrentRecoversExactLayout();
    void flippedCurrentAndLkgRecoverFromBackup();
    // 3. wrong schema
    void wrongSchemaIsQuarantinedAndRecovered_data();
    void wrongSchemaIsQuarantinedAndRecovered();
    void newerSchemaFileIsNotOverwrittenBySave();
    void newerSchemaLastKnownGoodIsNotOverwrittenBySave();
    // 4. locked file
    void lockedCurrentLoadsLastKnownGoodWithoutQuarantine();
    void saveWhileCurrentExclusivelyLockedChangesNothing();
    void saveWhileReaderBlocksRenameChangesNothing();
    void lockedCurrentAndLkgLoadFromBackup();
    void everythingLockedIsEmptyThenFullAfterUnlock();
    void lockedLastKnownGoodDuringSaveThenCorruptCurrent();
    // 5. read-only / unusable folders
    void readOnlyFolderValidLayoutLoadsAndSaveFailsClean();
    void readOnlyFolderCorruptCurrentIsLeftInPlace();
    void unavailableQuarantineStillRecovers();
    void corruptCurrentNotOverwrittenWhenQuarantineFailed();
    void saveWithoutLoadQuarantinesCorruptFilesFirst();
    void unavailableBackupFolderStillLeavesARecoveryPoint();
    void noRecoveryPointAtAllIsReported();
    // 6. a snapshot that could not be loaded back must never reach the disk
    void invalidSnapshotIsRejectedBeforeAnythingChanges_data();
    void invalidSnapshotIsRejectedBeforeAnythingChanges();
    void invalidSnapshotIsRejectedBySaveLayoutFile();
    // 7. found while reading the fallback code
    void sameMillisecondBackupsPreferTheLaterSave();
    void backupSuffixesSortNumerically();
    void rotationPrunesTheOldestSuffixes();
    void lastKnownGoodBeatsAnOlderBackup();
};

namespace {

// Two verified saves: kOld, then kNew. current == last-known-good == kNew; backups hold both.
// The pause keeps the two backup names in different milliseconds (see the same-millisecond test).
bool seed(WorkspaceRecoveryManager& mgr)
{
    if (mgr.save(kOld) != SaveStatus::Ok) {
        return false;
    }
    QTest::qSleep(5);
    return mgr.save(kNew) == SaveStatus::Ok;
}

// Corrupt current -> exact newest layout from last-known-good, one byte-exact quarantine copy,
// bad file untouched by load, and a later save makes current healthy again.
void expectRecoveredFromLkg(WorkspaceRecoveryManager& mgr, const QByteArray& bad)
{
    QVERIFY(writeFile(mgr.currentPath(), bad));
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::LastKnownGood);
    QVERIFY(same(r.snapshot, kNew));
    QCOMPARE(r.quarantined.size(), std::size_t(1));
    QCOMPARE(readFile(r.quarantined[0]), bad);
    QCOMPARE(readFile(mgr.currentPath()), bad);

    LayoutSnapshot unused;
    if (loadBytes(bad, unused) == LoadStatus::SchemaTooNew) {
        // A newer build's file is not corruption to heal: saving is refused and it stays in place.
        QCOMPARE(static_cast<int>(mgr.save(r.snapshot)), static_cast<int>(SaveStatus::TargetSchemaTooNew));
        QCOMPARE(readFile(mgr.currentPath()), bad);
        return;
    }
    QCOMPARE(static_cast<int>(mgr.save(r.snapshot)), static_cast<int>(SaveStatus::Ok));
    const RecoveryLoadResult healed = mgr.load();
    QCOMPARE(healed.source, LoadSource::Current);
    QVERIFY(same(healed.snapshot, kNew));
    QVERIFY(healed.quarantined.empty());
    QCOMPARE(readFile(r.quarantined[0]), bad);
}

} // namespace

void WorkspaceCorruptionTests::everyTruncationIsRejected()
{
    const QByteArray full = layoutBytes(kNew);
    QVERIFY(!full.isEmpty());
    int harmless = 0;
    for (qsizetype len = 0; len < full.size(); ++len) {
        LayoutSnapshot out;
        if (loadBytes(full.left(len), out) == LoadStatus::Ok) {
            if (!same(out, kNew)) {
                QFAIL(qPrintable(QStringLiteral("prefix of %1 bytes loaded as a DIFFERENT layout").arg(len)));
            }
            ++harmless;
        }
    }
    qInfo("truncation points checked: %lld, loaded with identical items: %d",
          static_cast<long long>(full.size()), harmless);
}

void WorkspaceCorruptionTests::truncatedCurrentRecoversExactLayout_data()
{
    QTest::addColumn<int>("length");
    const int n = static_cast<int>(layoutBytes(kNew).size());
    QTest::newRow("zero bytes") << 0;
    QTest::newRow("one byte") << 1;
    QTest::newRow("quarter") << n / 4;
    QTest::newRow("half") << n / 2;
    QTest::newRow("last byte missing") << n - 1;
}

void WorkspaceCorruptionTests::truncatedCurrentRecoversExactLayout()
{
    QFETCH(int, length);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    expectRecoveredFromLkg(mgr, layoutBytes(kNew).left(length));
}

void WorkspaceCorruptionTests::truncatedCurrentAndLkgRecoverFromBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const QByteArray full = layoutBytes(kNew);
    QVERIFY(writeFile(mgr.currentPath(), full.left(40)));
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), full.left(90)));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Backup);
    QVERIFY(same(r.snapshot, kNew));
    QCOMPARE(r.quarantined.size(), std::size_t(2));
    QCOMPARE(readFile(r.quarantined[0]), full.left(40));
    QCOMPARE(readFile(r.quarantined[1]), full.left(90));
}

void WorkspaceCorruptionTests::everyRecoveryPointTruncatedKeepsAllEvidence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QStringList paths{mgr.currentPath(), mgr.lastKnownGoodPath()};
    const QDir backups(mgr.backupDir());
    for (const QString& name : backups.entryList(QDir::Files)) {
        paths << backups.filePath(name);
    }
    QCOMPARE(paths.size(), 4);
    for (const QString& p : paths) {
        QVERIFY(writeFile(p, readFile(p).left(33)));
    }
    const auto before = treeOf(dir.path());

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Empty);
    QVERIFY(r.snapshot.items.empty());
    QCOMPARE(r.quarantined.size(), std::size_t(4));
    // load() only added quarantine copies; every file that existed before is byte-identical.
    const auto after = treeOf(dir.path());
    for (auto it = before.cbegin(); it != before.cend(); ++it) {
        QCOMPARE(after.value(it.key()), it.value());
    }
    QCOMPARE(after.size(), before.size() + 4);
}

void WorkspaceCorruptionTests::everySingleBitFlipIsRejectedOrHarmless()
{
    const QByteArray full = layoutBytes(kNew);
    QVERIFY(!full.isEmpty());
    int rejected = 0;
    int harmless = 0;
    // One bit of every byte (the bit position rotates); all eight would take minutes on a database file.
    for (qsizetype i = 0; i < full.size(); ++i) {
        QByteArray flipped = full;
        flipped[i] = static_cast<char>(flipped[i] ^ (1 << (i % 8)));
        LayoutSnapshot out;
        if (loadBytes(flipped, out) != LoadStatus::Ok) {
            ++rejected;
        } else if (same(out, kNew)) {
            ++harmless; // free space or a header field SQLite does not depend on
        } else {
            QFAIL(qPrintable(QStringLiteral("flip of byte %1 bit %2 loaded as a DIFFERENT layout").arg(i).arg(i % 8)));
        }
    }
    qInfo("bit flips: %d rejected, %d loaded with identical items, 0 loaded wrong", rejected, harmless);
}

void WorkspaceCorruptionTests::flippedCurrentRecoversExactLayout_data()
{
    QTest::addColumn<QByteArray>("bad");
    const QByteArray full = layoutBytes(kNew);
    auto flip = [&full](qsizetype at) {
        QByteArray b = full;
        b[at] = static_cast<char>(b[at] ^ 0xFF);
        return b;
    };
    const QByteArray checksum = layoutChecksum(kNew);
    QTest::newRow("first byte") << flip(0);
    QTest::newRow("item key") << flip(full.indexOf("item-7") + 2);
    QTest::newRow("checksum digit") << flip(full.indexOf(checksum) + 20);
    QTest::newRow("one coordinate changed")
        << altered(full, {QStringLiteral("UPDATE layout_items SET x = 5900 WHERE seq = 0")});
    QTest::newRow("one row deleted") << altered(full, {QStringLiteral("DELETE FROM layout_items WHERE seq = 7")});
    QTest::newRow("all zero bytes") << QByteArray(full.size(), '\0');
}

void WorkspaceCorruptionTests::flippedCurrentRecoversExactLayout()
{
    QFETCH(QByteArray, bad);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QVERIFY(!bad.isNull());
    QVERIFY(bad != layoutBytes(kNew));
    expectRecoveredFromLkg(mgr, bad);
}

void WorkspaceCorruptionTests::flippedCurrentAndLkgRecoverFromBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const QByteArray bad = altered(layoutBytes(kNew),
                                   {QStringLiteral("UPDATE layout_items SET x = 5900 WHERE seq = 0")});
    QVERIFY(writeFile(mgr.currentPath(), bad));
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), bad));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Backup);
    QVERIFY(same(r.snapshot, kNew));
    QCOMPARE(r.quarantined.size(), std::size_t(2));
}

void WorkspaceCorruptionTests::wrongSchemaIsQuarantinedAndRecovered_data()
{
    QTest::addColumn<QByteArray>("bad");
    const QByteArray full = layoutBytes(kNew);
    const auto sql = [&full](const char* statement) { return altered(full, {QString::fromLatin1(statement)}); };
    QTest::newRow("newer by one") << atSchema(kNew, kLayoutSchemaVersion + 1);
    QTest::newRow("far newer") << atSchema(kNew, 999);
    QTest::newRow("older, no migration") << atSchema(kNew, 0);
    QTest::newRow("negative") << atSchema(kNew, -1);
    QTest::newRow("only the version field changed") << sql("PRAGMA user_version = 2");
    QTest::newRow("another application id") << sql("PRAGMA application_id = 1");
    QTest::newRow("missing items table") << sql("DROP TABLE layout_items");
    QTest::newRow("missing meta table") << sql("DROP TABLE layout_meta");
    QTest::newRow("no checksum") << sql("DELETE FROM layout_meta");
    QTest::newRow("duplicate key") << sql("UPDATE layout_items SET item_key = 'a'");
    QTest::newRow("x is a string") << sql("UPDATE layout_items SET x = 'one' WHERE seq = 0");
    QTest::newRow("x is fractional") << sql("UPDATE layout_items SET x = 1.5 WHERE seq = 0");
    QTest::newRow("y out of int range") << sql("UPDATE layout_items SET y = 1000000000000 WHERE seq = 0");
    QTest::newRow("a JSON file") << QByteArray("{\"body\":{},\"checksum\":\"\"}");
}

void WorkspaceCorruptionTests::wrongSchemaIsQuarantinedAndRecovered()
{
    QFETCH(QByteArray, bad);
    LayoutSnapshot out;
    QVERIFY(!bad.isNull());
    QVERIFY(loadBytes(bad, out) != LoadStatus::Ok);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    expectRecoveredFromLkg(mgr, bad);
}

void WorkspaceCorruptionTests::newerSchemaFileIsNotOverwrittenBySave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const QByteArray newer = atSchema(kNew, kLayoutSchemaVersion + 1);
    QVERIFY(writeFile(mgr.currentPath(), newer));
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.quarantined.size(), std::size_t(1));

    const auto before = treeOf(dir.path());
    QCOMPARE(static_cast<int>(mgr.save(r.snapshot)), static_cast<int>(SaveStatus::TargetSchemaTooNew));
    QCOMPARE(treeOf(dir.path()), before);
}

void WorkspaceCorruptionTests::newerSchemaLastKnownGoodIsNotOverwrittenBySave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QVERIFY(QFile::remove(mgr.currentPath()));
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), atSchema(kNew, kLayoutSchemaVersion + 1)));
    const auto before = treeOf(dir.path());
    QCOMPARE(static_cast<int>(mgr.save(kOld)), static_cast<int>(SaveStatus::TargetSchemaTooNew));
    QCOMPARE(treeOf(dir.path()), before);
}

#ifdef Q_OS_WIN

void WorkspaceCorruptionTests::lockedCurrentLoadsLastKnownGoodWithoutQuarantine()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const auto before = treeOf(dir.path());

    FileLock lock(mgr.currentPath());
    QVERIFY(lock.held());
    LayoutSnapshot out;
    QCOMPARE(loadLayoutFile(mgr.currentPath(), out), LoadStatus::ReadError);
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::LastKnownGood);
    QVERIFY(same(r.snapshot, kNew));
    QVERIFY(r.quarantined.empty()); // locked is not corrupt
    QVERIFY(!r.warnings.empty());

    lock.release();
    QCOMPARE(treeOf(dir.path()), before);
    QCOMPARE(mgr.load().source, LoadSource::Current);
}

void WorkspaceCorruptionTests::saveWhileCurrentExclusivelyLockedChangesNothing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const auto before = treeOf(dir.path());

    FileLock lock(mgr.currentPath());
    QVERIFY(lock.held());
    QCOMPARE(mgr.save(makeLayout(9000)), SaveStatus::CommitError);
    lock.release();
    QCOMPARE(treeOf(dir.path()), before); // also proves no .tmp or .bak was left behind
}

void WorkspaceCorruptionTests::saveWhileReaderBlocksRenameChangesNothing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const auto before = treeOf(dir.path());

    // Typical antivirus / editor handle: others may read and write, but not rename or delete.
    FileLock lock(mgr.currentPath(), FILE_SHARE_READ | FILE_SHARE_WRITE);
    QVERIFY(lock.held());
    QCOMPARE(mgr.save(makeLayout(9000)), SaveStatus::CommitError);
    QCOMPARE(treeOf(dir.path()), before);
    lock.release();
    QCOMPARE(mgr.save(makeLayout(9000)), SaveStatus::Ok);
}

void WorkspaceCorruptionTests::lockedCurrentAndLkgLoadFromBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    FileLock current(mgr.currentPath());
    FileLock lkg(mgr.lastKnownGoodPath());
    QVERIFY(current.held() && lkg.held());

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Backup);
    QVERIFY(same(r.snapshot, kNew));
    QVERIFY(r.quarantined.empty());
}

void WorkspaceCorruptionTests::everythingLockedIsEmptyThenFullAfterUnlock()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const auto before = treeOf(dir.path());
    {
        std::vector<std::unique_ptr<FileLock>> locks;
        for (const QString& rel : before.keys()) {
            locks.push_back(std::make_unique<FileLock>(dir.filePath(rel)));
            QVERIFY(locks.back()->held());
        }
        const RecoveryLoadResult r = mgr.load();
        QCOMPARE(r.source, LoadSource::Empty);
        QVERIFY(r.quarantined.empty());
        QVERIFY(mgr.save(r.snapshot) != SaveStatus::Ok); // the empty result cannot replace the layout
    }
    QCOMPARE(treeOf(dir.path()), before);
    const RecoveryLoadResult again = mgr.load();
    QCOMPARE(again.source, LoadSource::Current);
    QVERIFY(same(again.snapshot, kNew));
}

void WorkspaceCorruptionTests::lockedLastKnownGoodDuringSaveThenCorruptCurrent()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QCOMPARE(mgr.save(kOld), SaveStatus::Ok);
    QTest::qSleep(5);
    {
        FileLock lkg(mgr.lastKnownGoodPath(), FILE_SHARE_READ);
        QVERIFY(lkg.held());
        QCOMPARE(mgr.save(kNew), SaveStatus::Ok); // promotion to last-known-good fails silently
    }
    QVERIFY(writeFile(mgr.currentPath(), QByteArray("torn")));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::Backup));
    QVERIFY(same(r.snapshot, kNew));
}

void WorkspaceCorruptionTests::readOnlyFolderValidLayoutLoadsAndSaveFailsClean()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const auto before = treeOf(dir.path());

    DenyFolderWrites deny(dir.path());
    if (!deny.applied()) {
        QSKIP("icacls could not apply a deny entry to the temp folder");
    }
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Current);
    QVERIFY(same(r.snapshot, kNew));
    QCOMPARE(mgr.save(makeLayout(9000)), SaveStatus::TempWriteError);
    QCOMPARE(treeOf(dir.path()), before);

    deny.release();
    QCOMPARE(mgr.save(makeLayout(9000)), SaveStatus::Ok);
}

void WorkspaceCorruptionTests::readOnlyFolderCorruptCurrentIsLeftInPlace()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const QByteArray bad = layoutBytes(kNew).left(77);
    QVERIFY(writeFile(mgr.currentPath(), bad));
    const auto before = treeOf(dir.path());

    DenyFolderWrites deny(dir.path());
    if (!deny.applied()) {
        QSKIP("icacls could not apply a deny entry to the temp folder");
    }
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::LastKnownGood);
    QVERIFY(same(r.snapshot, kNew));
    QVERIFY(r.quarantined.empty()); // quarantine/ cannot be created
    QVERIFY(!QDir(mgr.quarantineDir()).exists());
    QCOMPARE(static_cast<int>(mgr.save(r.snapshot)), static_cast<int>(SaveStatus::QuarantineError));
    QCOMPARE(treeOf(dir.path()), before);

    deny.release();
    const RecoveryLoadResult later = mgr.load();
    QCOMPARE(later.quarantined.size(), std::size_t(1));
    QCOMPARE(readFile(later.quarantined[0]), bad);
}

#else

#define WIN_ONLY(name) void WorkspaceCorruptionTests::name() { QSKIP("Windows file locking / ACLs"); }
WIN_ONLY(lockedCurrentLoadsLastKnownGoodWithoutQuarantine)
WIN_ONLY(saveWhileCurrentExclusivelyLockedChangesNothing)
WIN_ONLY(saveWhileReaderBlocksRenameChangesNothing)
WIN_ONLY(lockedCurrentAndLkgLoadFromBackup)
WIN_ONLY(everythingLockedIsEmptyThenFullAfterUnlock)
WIN_ONLY(lockedLastKnownGoodDuringSaveThenCorruptCurrent)
WIN_ONLY(readOnlyFolderValidLayoutLoadsAndSaveFailsClean)
WIN_ONLY(readOnlyFolderCorruptCurrentIsLeftInPlace)

#endif

void WorkspaceCorruptionTests::unavailableQuarantineStillRecovers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QVERIFY(writeFile(mgr.quarantineDir(), QByteArray("a file where the folder should be")));
    const QByteArray bad = layoutBytes(kNew).left(77);
    QVERIFY(writeFile(mgr.currentPath(), bad));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::LastKnownGood);
    QVERIFY(same(r.snapshot, kNew));
    QVERIFY(r.quarantined.empty());
    QVERIFY(!r.warnings.empty());
    QCOMPARE(readFile(mgr.currentPath()), bad);
}

void WorkspaceCorruptionTests::corruptCurrentNotOverwrittenWhenQuarantineFailed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QVERIFY(writeFile(mgr.quarantineDir(), QByteArray("a file where the folder should be")));
    const QByteArray bad = layoutBytes(kNew).left(77);
    QVERIFY(writeFile(mgr.currentPath(), bad));

    const RecoveryLoadResult r = mgr.load();
    const auto before = treeOf(dir.path());
    QCOMPARE(static_cast<int>(mgr.save(r.snapshot)), static_cast<int>(SaveStatus::QuarantineError));
    QCOMPARE(treeOf(dir.path()), before);

    // Once quarantine works again, the same save goes through and the bad bytes are kept.
    QVERIFY(QFile::remove(mgr.quarantineDir()));
    QCOMPARE(static_cast<int>(mgr.save(r.snapshot)), static_cast<int>(SaveStatus::Ok));
    const QDir q(mgr.quarantineDir());
    const QStringList copies = q.entryList(QDir::Files);
    QCOMPARE(copies.size(), 1);
    QCOMPARE(readFile(q.filePath(copies[0])), bad);
}

void WorkspaceCorruptionTests::saveWithoutLoadQuarantinesCorruptFilesFirst()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QVERIFY(writeFile(mgr.currentPath(), QByteArray("bad current")));
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), QByteArray("bad last-known-good")));

    QCOMPARE(static_cast<int>(mgr.save(kOld)), static_cast<int>(SaveStatus::Ok));
    const QDir q(mgr.quarantineDir());
    QStringList contents;
    for (const QString& name : q.entryList(QDir::Files)) {
        contents << QString::fromLatin1(readFile(q.filePath(name)));
    }
    contents.sort();
    QCOMPARE(contents, (QStringList{QStringLiteral("bad current"), QStringLiteral("bad last-known-good")}));
}

void WorkspaceCorruptionTests::unavailableBackupFolderStillLeavesARecoveryPoint()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(writeFile(mgr.backupDir(), QByteArray("a file where the folder should be")));
    QCOMPARE(mgr.save(kNew), SaveStatus::Ok);
    QVERIFY(writeFile(mgr.currentPath(), QByteArray("torn")));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::LastKnownGood));
    QVERIFY(same(r.snapshot, kNew));
}

void WorkspaceCorruptionTests::noRecoveryPointAtAllIsReported()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(writeFile(mgr.backupDir(), QByteArray("a file where the folder should be")));
    QVERIFY(QDir().mkpath(mgr.lastKnownGoodPath() + QStringLiteral("/occupied")));
    QCOMPARE(static_cast<int>(mgr.save(kNew)), static_cast<int>(SaveStatus::RecoveryPointError));
    LayoutSnapshot current; // the status means: current was saved, only the recovery points are missing
    QCOMPARE(static_cast<int>(loadLayoutFile(mgr.currentPath(), current)), static_cast<int>(LoadStatus::Ok));
    QVERIFY(same(current, kNew));
}

void WorkspaceCorruptionTests::invalidSnapshotIsRejectedBeforeAnythingChanges_data()
{
    QTest::addColumn<int>("schema");
    QTest::addColumn<bool>("duplicateKey");
    QTest::addColumn<QByteArray>("currentBefore"); // empty = leave the healthy seeded file
    QTest::newRow("duplicate keys, healthy current") << kLayoutSchemaVersion << true << QByteArray();
    QTest::newRow("duplicate keys, corrupt current") << kLayoutSchemaVersion << true << QByteArray("torn");
    QTest::newRow("newer schema snapshot") << kLayoutSchemaVersion + 1 << false << QByteArray();
    QTest::newRow("older schema snapshot") << 0 << false << QByteArray();
}

void WorkspaceCorruptionTests::invalidSnapshotIsRejectedBeforeAnythingChanges()
{
    QFETCH(int, schema);
    QFETCH(bool, duplicateKey);
    QFETCH(QByteArray, currentBefore);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    if (!currentBefore.isEmpty()) {
        QVERIFY(writeFile(mgr.currentPath(), currentBefore));
    }
    const auto before = treeOf(dir.path());

    LayoutSnapshot invalid = kOld;
    invalid.schemaVersion = schema;
    if (duplicateKey) {
        invalid.items.push_back(invalid.items.front());
    }
    const SaveStatus status = mgr.save(invalid);
    QVERIFY(status != SaveStatus::Ok);
    QCOMPARE(treeOf(dir.path()), before); // no swap, no temp, no backup, no quarantine copy
    QCOMPARE(QString::fromLatin1(toString(status)), QStringLiteral("InvalidSnapshot"));
}

void WorkspaceCorruptionTests::invalidSnapshotIsRejectedBySaveLayoutFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.db"));
    QCOMPARE(static_cast<int>(saveLayoutFile(path, kNew)), static_cast<int>(SaveStatus::Ok));
    const auto before = treeOf(dir.path());

    LayoutSnapshot invalid = kOld;
    invalid.items.push_back(invalid.items.front());
    QVERIFY(saveLayoutFile(path, invalid) != SaveStatus::Ok);
    QCOMPARE(treeOf(dir.path()), before);
}

void WorkspaceCorruptionTests::sameMillisecondBackupsPreferTheLaterSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(QDir().mkpath(mgr.backupDir()));
    // The exact names save() produces for two saves inside one millisecond: the second gets "-1".
    const QDir backups(mgr.backupDir());
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000.db")), layoutBytes(kOld)));
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000-1.db")), layoutBytes(kNew)));

    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(r.source, LoadSource::Backup);
    QVERIFY(same(r.snapshot, kNew));
}

void WorkspaceCorruptionTests::backupSuffixesSortNumerically()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(QDir().mkpath(mgr.backupDir()));
    const QDir backups(mgr.backupDir());
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000-2.db")), layoutBytes(kOld)));
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000-10.db")), layoutBytes(kNew)));
    QVERIFY(same(mgr.load().snapshot, kNew));
}

void WorkspaceCorruptionTests::rotationPrunesTheOldestSuffixes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(QDir().mkpath(mgr.backupDir()));
    const QDir backups(mgr.backupDir());
    const QString base = QStringLiteral("layout-20000101-000000-000");
    QVERIFY(writeFile(backups.filePath(base + QStringLiteral(".db")), layoutBytes(kOld)));
    for (int n = 1; n <= 10; ++n) {
        QVERIFY(writeFile(backups.filePath(QStringLiteral("%1-%2.db").arg(base).arg(n)), layoutBytes(kOld)));
    }
    // 11 existing + 1 new = 12, so exactly the two oldest must go.
    QCOMPARE(static_cast<int>(mgr.save(kNew)), static_cast<int>(SaveStatus::Ok));
    QCOMPARE(backups.entryList(QDir::Files).size(), kKeepBackups);
    QVERIFY(!backups.exists(base + QStringLiteral(".db")));
    QVERIFY(!backups.exists(base + QStringLiteral("-1.db")));
    for (int n = 2; n <= 10; ++n) {
        QVERIFY(backups.exists(QStringLiteral("%1-%2.db").arg(base).arg(n)));
    }
}

void WorkspaceCorruptionTests::lastKnownGoodBeatsAnOlderBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(QDir().mkpath(mgr.backupDir()));
    const QString older = QDir(mgr.backupDir()).filePath(QStringLiteral("layout-20261216-120000-000.db"));
    QVERIFY(writeFile(older, layoutBytes(kOld)));
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), layoutBytes(kNew)));
    {
        QFile f(older);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTimeUtc().addSecs(-3600), QFileDevice::FileModificationTime));
    }
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::LastKnownGood));
    QVERIFY(same(r.snapshot, kNew));
}

QTEST_GUILESS_MAIN(WorkspaceCorruptionTests)
#include "WorkspaceCorruptionTests.moc"
