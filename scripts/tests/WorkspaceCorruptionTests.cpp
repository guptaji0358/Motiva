// M06-T02 corruption drill. Everything runs inside QTemporaryDir; no app data, no desktop, no shell.
// Defects F1-F5 found by the drill are fixed; their tests are named in
// new-feature/research/m06-t02-corruption.md.
#include "workspace/LayoutPersistence.h"
#include "workspace/WorkspaceRecoveryManager.h"

#include <QtTest>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

QByteArray readFile(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(bytes) == bytes.size();
}

// A correctly checksummed file around an arbitrary body, so that only the body is wrong.
QByteArray signedFile(const QJsonObject& body)
{
    const QByteArray canonical = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QJsonObject top;
    top.insert(QStringLiteral("body"), body);
    top.insert(QStringLiteral("checksum"),
               QString::fromLatin1(QCryptographicHash::hash(canonical, QCryptographicHash::Sha256).toHex()));
    return QJsonDocument(top).toJson(QJsonDocument::Compact);
}

QJsonObject goodBody()
{
    return QJsonDocument::fromJson(serializeLayout(kNew)).object().value(QStringLiteral("body")).toObject();
}

QByteArray withBodyField(const QString& field, const QJsonValue& value)
{
    QJsonObject body = goodBody();
    if (value.isUndefined()) {
        body.remove(field);
    } else {
        body.insert(field, value);
    }
    return signedFile(body);
}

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
    if (parseLayout(bad, unused) == LoadStatus::SchemaTooNew) {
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
    const QByteArray full = serializeLayout(kNew);
    for (qsizetype len = 0; len < full.size(); ++len) {
        LayoutSnapshot out;
        if (parseLayout(full.left(len), out) == LoadStatus::Ok) {
            QFAIL(qPrintable(QStringLiteral("prefix of %1 bytes loaded as valid").arg(len)));
        }
    }
    qInfo("truncation points checked: %lld", static_cast<long long>(full.size()));
}

void WorkspaceCorruptionTests::truncatedCurrentRecoversExactLayout_data()
{
    QTest::addColumn<int>("length");
    const int n = static_cast<int>(serializeLayout(kNew).size());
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
    expectRecoveredFromLkg(mgr, serializeLayout(kNew).left(length));
}

void WorkspaceCorruptionTests::truncatedCurrentAndLkgRecoverFromBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    const QByteArray full = serializeLayout(kNew);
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
    const QByteArray full = serializeLayout(kNew);
    int rejected = 0;
    int harmless = 0;
    for (qsizetype i = 0; i < full.size(); ++i) {
        for (int bit = 0; bit < 8; ++bit) {
            QByteArray flipped = full;
            flipped[i] = static_cast<char>(flipped[i] ^ (1 << bit));
            LayoutSnapshot out;
            if (parseLayout(flipped, out) != LoadStatus::Ok) {
                ++rejected;
            } else if (same(out, kNew)) {
                ++harmless; // e.g. a hex digit of the checksum changed case
            } else {
                QFAIL(qPrintable(QStringLiteral("flip of byte %1 bit %2 loaded as a DIFFERENT layout").arg(i).arg(bit)));
            }
        }
    }
    qInfo("bit flips: %d rejected, %d loaded with identical items, 0 loaded wrong", rejected, harmless);
}

void WorkspaceCorruptionTests::flippedCurrentRecoversExactLayout_data()
{
    QTest::addColumn<QByteArray>("bad");
    const QByteArray full = serializeLayout(kNew);
    auto flip = [&full](qsizetype at) {
        QByteArray b = full;
        b[at] = static_cast<char>(b[at] ^ 0xFF);
        return b;
    };
    QTest::newRow("first byte") << flip(0);
    QTest::newRow("item key") << flip(full.indexOf("item-7") + 2);
    QTest::newRow("coordinate") << flip(full.indexOf("\"x\":") + 4);
    QTest::newRow("checksum digit") << flip(full.indexOf("\"checksum\":\"") + 20);
    QTest::newRow("last byte") << flip(full.size() - 1);
    QByteArray valueChange = full;
    valueChange.replace("\"x\":5000", "\"x\":5900");
    QTest::newRow("valid json, one digit changed") << valueChange;
    QTest::newRow("all zero bytes") << QByteArray(full.size(), '\0');
}

void WorkspaceCorruptionTests::flippedCurrentRecoversExactLayout()
{
    QFETCH(QByteArray, bad);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QVERIFY(bad != serializeLayout(kNew));
    expectRecoveredFromLkg(mgr, bad);
}

void WorkspaceCorruptionTests::flippedCurrentAndLkgRecoverFromBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(seed(mgr));
    QByteArray bad = serializeLayout(kNew);
    bad.replace("\"x\":5000", "\"x\":5900");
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
    const QString v = QStringLiteral("schemaVersion");
    const QString items = QStringLiteral("items");
    QTest::newRow("newer by one") << withBodyField(v, kLayoutSchemaVersion + 1);
    QTest::newRow("far newer") << withBodyField(v, 999);
    QTest::newRow("older, no migration") << withBodyField(v, 0);
    QTest::newRow("negative") << withBodyField(v, -1);
    QTest::newRow("fractional") << withBodyField(v, 1.5);
    QTest::newRow("string") << withBodyField(v, QStringLiteral("1"));
    QTest::newRow("null") << withBodyField(v, QJsonValue(QJsonValue::Null));
    QTest::newRow("missing version") << withBodyField(v, QJsonValue(QJsonValue::Undefined));
    QTest::newRow("missing items") << withBodyField(items, QJsonValue(QJsonValue::Undefined));
    QTest::newRow("items is an object") << withBodyField(items, QJsonObject());
    QTest::newRow("item is a number") << withBodyField(items, QJsonArray{7});
    const QJsonObject dup{{QStringLiteral("key"), QStringLiteral("a")}, {QStringLiteral("x"), 1}, {QStringLiteral("y"), 1}};
    QTest::newRow("duplicate key") << withBodyField(items, QJsonArray{dup, dup});
    QJsonObject textX = dup;
    textX.insert(QStringLiteral("x"), QStringLiteral("1"));
    QTest::newRow("x is a string") << withBodyField(items, QJsonArray{textX});
    QJsonObject hugeY = dup;
    hugeY.insert(QStringLiteral("y"), 1e12);
    QTest::newRow("y out of int range") << withBodyField(items, QJsonArray{hugeY});
    QTest::newRow("top level is an array") << QByteArray("[1,2,3]");
    QTest::newRow("no checksum") << QJsonDocument(QJsonObject{{QStringLiteral("body"), goodBody()}}).toJson(QJsonDocument::Compact);
}

void WorkspaceCorruptionTests::wrongSchemaIsQuarantinedAndRecovered()
{
    QFETCH(QByteArray, bad);
    LayoutSnapshot out;
    QVERIFY(parseLayout(bad, out) != LoadStatus::Ok);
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
    const QByteArray newer = withBodyField(QStringLiteral("schemaVersion"), kLayoutSchemaVersion + 1);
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
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), withBodyField(QStringLiteral("schemaVersion"), kLayoutSchemaVersion + 1)));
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
    const QByteArray bad = serializeLayout(kNew).left(77);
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
    const QByteArray bad = serializeLayout(kNew).left(77);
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
    const QByteArray bad = serializeLayout(kNew).left(77);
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
    const QString path = dir.filePath(QStringLiteral("layout.json"));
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
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000.json")), serializeLayout(kOld)));
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000-1.json")), serializeLayout(kNew)));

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
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000-2.json")), serializeLayout(kOld)));
    QVERIFY(writeFile(backups.filePath(QStringLiteral("layout-20261216-120000-000-10.json")), serializeLayout(kNew)));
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
    QVERIFY(writeFile(backups.filePath(base + QStringLiteral(".json")), serializeLayout(kOld)));
    for (int n = 1; n <= 10; ++n) {
        QVERIFY(writeFile(backups.filePath(QStringLiteral("%1-%2.json").arg(base).arg(n)), serializeLayout(kOld)));
    }
    // 11 existing + 1 new = 12, so exactly the two oldest must go.
    QCOMPARE(static_cast<int>(mgr.save(kNew)), static_cast<int>(SaveStatus::Ok));
    QCOMPARE(backups.entryList(QDir::Files).size(), kKeepBackups);
    QVERIFY(!backups.exists(base + QStringLiteral(".json")));
    QVERIFY(!backups.exists(base + QStringLiteral("-1.json")));
    for (int n = 2; n <= 10; ++n) {
        QVERIFY(backups.exists(QStringLiteral("%1-%2.json").arg(base).arg(n)));
    }
}

void WorkspaceCorruptionTests::lastKnownGoodBeatsAnOlderBackup()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    WorkspaceRecoveryManager mgr(dir.path());
    QVERIFY(QDir().mkpath(mgr.backupDir()));
    const QString older = QDir(mgr.backupDir()).filePath(QStringLiteral("layout-20261216-120000-000.json"));
    QVERIFY(writeFile(older, serializeLayout(kOld)));
    QVERIFY(writeFile(mgr.lastKnownGoodPath(), serializeLayout(kNew)));
    {
        QFile f(older);
        QVERIFY(f.open(QIODevice::ReadWrite));
        QVERIFY(f.setFileTime(QDateTime::currentDateTimeUtc().addSecs(-3600), QFileDevice::FileModificationTime));
    }
    const RecoveryLoadResult r = mgr.load();
    QCOMPARE(static_cast<int>(r.source), static_cast<int>(LoadSource::LastKnownGood));
    QVERIFY(same(r.snapshot, kNew));
}

QTEST_APPLESS_MAIN(WorkspaceCorruptionTests)
#include "WorkspaceCorruptionTests.moc"
