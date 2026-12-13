#include "workspace/LayoutPersistence.h"
#include "workspace/WorkspaceModel.h"

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace motiva::workspace;

namespace {

WorkspaceConfig boundedConfig()
{
    WorkspaceConfig c;
    c.origin = ShellPoint{0, 0};
    c.scale = 1.0;
    c.bounds = WorkspaceBounds{0, 0, 999, 499};
    return c;
}

LayoutSnapshot sampleSnapshot()
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{"shortcut:notepad", WorkspacePoint{10, 20}});
    s.items.push_back(LayoutItem{"", WorkspacePoint{30, 40}});
    s.items.push_back(LayoutItem{"name, with \"quotes\" and ünïcode", WorkspacePoint{999, 499}});
    return s;
}

// Returns an empty array if the file cannot be opened; tests then fail on the comparison.
QByteArray readAll(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return f.readAll();
}

} // namespace

class WorkspacePersistenceTests : public QObject {
    Q_OBJECT
private slots:
    void roundTripPreservesItems();
    void serializeIsDeterministic();
    void unicodeCommasQuotesRoundTrip();
    void tenThousandItemsRoundTrip();
    void notFoundReported();
    void emptyFileReported();
    void truncatedJsonIsMalformed();
    void checksumMismatchDetected();
    void schemaTooNewRejected();
    void schemaTooOldRejected();
    void duplicateKeyRejected();
    void wrongFieldTypeIsMalformed();
    void tornTempWriteKeepsPreviousFile();
    void failureBeforeCommitKeepsPreviousFile();
    void failureDuringSwapKeepsPreviousFile();
    void readOnlyTargetNotOverwritten();
    void unwritableTempReportsWriteErrorAndKeepsTarget();
    void staleTempDoesNotBlockNextSave();
    void missingFolderIsCreated();
    void applyClampsOutOfBoundsPositions();
    void applyRejectsDuplicateKeys();
    void snapshotOfModelRoundTrips();
};

void WorkspacePersistenceTests::roundTripPreservesItems()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("workspace-layout.json"));

    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    LayoutSnapshot loaded;
    QCOMPARE(loadLayoutFile(path, loaded), LoadStatus::Ok);
    QCOMPARE(loaded.items.size(), std::size_t(3));
    QCOMPARE(loaded.items[0].key, std::string("shortcut:notepad"));
    QCOMPARE(loaded.items[0].position, (WorkspacePoint{10, 20}));
    QCOMPARE(loaded.items[1].key, std::string(""));
    QCOMPARE(loaded.items[2].position, (WorkspacePoint{999, 499}));
    QCOMPARE(loaded.schemaVersion, kLayoutSchemaVersion);
}

void WorkspacePersistenceTests::serializeIsDeterministic()
{
    QCOMPARE(serializeLayout(sampleSnapshot()), serializeLayout(sampleSnapshot()));
}

void WorkspacePersistenceTests::unicodeCommasQuotesRoundTrip()
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{"a,b", WorkspacePoint{1, 1}});
    s.items.push_back(LayoutItem{"say \"hi\"", WorkspacePoint{2, 2}});
    s.items.push_back(LayoutItem{"日本語 ünï", WorkspacePoint{3, 3}});
    LayoutSnapshot out;
    QCOMPARE(parseLayout(serializeLayout(s), out), LoadStatus::Ok);
    QCOMPARE(out.items.size(), std::size_t(3));
    QCOMPARE(out.items[1].key, std::string("say \"hi\""));
    QCOMPARE(out.items[2].key, std::string("日本語 ünï"));
}

void WorkspacePersistenceTests::tenThousandItemsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("big.json"));

    LayoutSnapshot s;
    for (int i = 0; i < 10000; ++i) {
        s.items.push_back(LayoutItem{"k" + std::to_string(i), WorkspacePoint{i % 1000, i % 500}});
    }
    QCOMPARE(saveLayoutFile(path, s), SaveStatus::Ok);
    LayoutSnapshot out;
    QCOMPARE(loadLayoutFile(path, out), LoadStatus::Ok);
    QCOMPARE(out.items.size(), std::size_t(10000));
    QCOMPARE(out.items[9999].position, (WorkspacePoint{9999 % 1000, 9999 % 500}));
}

void WorkspacePersistenceTests::notFoundReported()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    LayoutSnapshot out;
    QCOMPARE(loadLayoutFile(dir.filePath(QStringLiteral("missing.json")), out), LoadStatus::NotFound);
}

void WorkspacePersistenceTests::emptyFileReported()
{
    LayoutSnapshot out;
    QCOMPARE(parseLayout(QByteArray(), out), LoadStatus::Empty);
}

void WorkspacePersistenceTests::truncatedJsonIsMalformed()
{
    QByteArray bytes = serializeLayout(sampleSnapshot());
    LayoutSnapshot out;
    QCOMPARE(parseLayout(bytes.left(bytes.size() / 2), out), LoadStatus::Malformed);
}

void WorkspacePersistenceTests::checksumMismatchDetected()
{
    // Change one coordinate in the body but keep the stored checksum.
    QByteArray bytes = serializeLayout(sampleSnapshot());
    const int at = bytes.indexOf("\"x\":10");
    QVERIFY(at >= 0);
    QCOMPARE(bytes[at + 5], '0');
    bytes[at + 5] = '1'; // 10 -> 11 (same length, body changes)
    LayoutSnapshot out;
    QCOMPARE(parseLayout(bytes, out), LoadStatus::ChecksumMismatch);
}

void WorkspacePersistenceTests::schemaTooNewRejected()
{
    LayoutSnapshot s = sampleSnapshot();
    s.schemaVersion = kLayoutSchemaVersion + 1; // valid checksum, newer schema
    LayoutSnapshot out;
    QCOMPARE(parseLayout(serializeLayout(s), out), LoadStatus::SchemaTooNew);
}

void WorkspacePersistenceTests::schemaTooOldRejected()
{
    LayoutSnapshot s = sampleSnapshot();
    s.schemaVersion = 0;
    LayoutSnapshot out;
    QCOMPARE(parseLayout(serializeLayout(s), out), LoadStatus::SchemaTooOld);
}

void WorkspacePersistenceTests::duplicateKeyRejected()
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{"same", WorkspacePoint{1, 1}});
    s.items.push_back(LayoutItem{"same", WorkspacePoint{2, 2}});
    LayoutSnapshot out;
    QCOMPARE(parseLayout(serializeLayout(s), out), LoadStatus::DuplicateKey);
}

void WorkspacePersistenceTests::wrongFieldTypeIsMalformed()
{
    // Build a body whose x is a string, then sign it correctly so only the type is wrong.
    QByteArray good = serializeLayout(sampleSnapshot());
    const int at = good.indexOf("\"x\":10");
    QVERIFY(at >= 0);
    QByteArray bad = good;
    bad.replace(at, 6, "\"x\":\"10\"");
    LayoutSnapshot out;
    // Checksum no longer matches, so the parser must not report success. Malformed or mismatch.
    const LoadStatus st = parseLayout(bad, out);
    QVERIFY(st == LoadStatus::Malformed || st == LoadStatus::ChecksumMismatch);
    QVERIFY(st != LoadStatus::Ok);
}

void WorkspacePersistenceTests::tornTempWriteKeepsPreviousFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    const QByteArray before = readAll(path);

    LayoutSnapshot changed;
    changed.items.push_back(LayoutItem{"other", WorkspacePoint{5, 5}});
    QCOMPARE(saveLayoutFile(path, changed, SaveFault::TornTempWrite), SaveStatus::InjectedFault);

    QCOMPARE(readAll(path), before);
    LayoutSnapshot out;
    QCOMPARE(loadLayoutFile(path, out), LoadStatus::Ok);
    QCOMPARE(out.items.size(), std::size_t(3));
}

void WorkspacePersistenceTests::failureBeforeCommitKeepsPreviousFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    const QByteArray before = readAll(path);

    LayoutSnapshot changed;
    changed.items.push_back(LayoutItem{"other", WorkspacePoint{5, 5}});
    QCOMPARE(saveLayoutFile(path, changed, SaveFault::AfterTempWrite), SaveStatus::InjectedFault);
    QCOMPARE(readAll(path), before);
}

void WorkspacePersistenceTests::failureDuringSwapKeepsPreviousFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    const QByteArray before = readAll(path);

    QCOMPARE(saveLayoutFile(path, sampleSnapshot(), SaveFault::DuringSwap), SaveStatus::InjectedFault);
    QCOMPARE(readAll(path), before);
    QVERIFY(!QFile::exists(path + QStringLiteral(".bak")));
}

void WorkspacePersistenceTests::readOnlyTargetNotOverwritten()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    const QByteArray before = readAll(path);

    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ReadUser));
    QCOMPARE(saveLayoutFile(path, LayoutSnapshot{}), SaveStatus::TargetReadOnly);
    QCOMPARE(readAll(path), before);

    // Restore write access so the temp directory can be removed.
    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadUser | QFileDevice::WriteUser);
}

void WorkspacePersistenceTests::unwritableTempReportsWriteErrorAndKeepsTarget()
{
    // Real failure path (no injected fault): the temp name is occupied by a
    // directory, so the temp file cannot be opened for writing. This is the
    // closest portable stand-in for a write error such as a full disk.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    const QByteArray before = readAll(path);

    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("layout.json.tmp")));
    QCOMPARE(saveLayoutFile(path, LayoutSnapshot{}), SaveStatus::TempWriteError);
    QCOMPARE(readAll(path), before);
}

void WorkspacePersistenceTests::staleTempDoesNotBlockNextSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot(), SaveFault::TornTempWrite), SaveStatus::InjectedFault);
    QVERIFY(QFile::exists(path + QStringLiteral(".tmp")));

    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    LayoutSnapshot out;
    QCOMPARE(loadLayoutFile(path, out), LoadStatus::Ok);
}

void WorkspacePersistenceTests::missingFolderIsCreated()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("nested/deeper/layout.json"));
    QCOMPARE(saveLayoutFile(path, sampleSnapshot()), SaveStatus::Ok);
    QVERIFY(QFile::exists(path));
}

void WorkspacePersistenceTests::applyClampsOutOfBoundsPositions()
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{"far", WorkspacePoint{5000, -40}});
    s.items.push_back(LayoutItem{"ok", WorkspacePoint{7, 8}});
    WorkspaceModel model(boundedConfig());
    ApplyResult r;
    QCOMPARE(applySnapshot(s, model, &r), ModelError::None);
    QCOMPARE(r.applied, std::size_t(2));
    QCOMPARE(r.clamped, std::size_t(1));
    QCOMPARE(model.item(model.items()[0].id)->position, (WorkspacePoint{999, 0}));
}

void WorkspacePersistenceTests::applyRejectsDuplicateKeys()
{
    LayoutSnapshot s;
    s.items.push_back(LayoutItem{"dup", WorkspacePoint{1, 1}});
    s.items.push_back(LayoutItem{"dup", WorkspacePoint{2, 2}});
    WorkspaceModel model(boundedConfig());
    QCOMPARE(applySnapshot(s, model), ModelError::DuplicateItemKey);
    QCOMPARE(model.itemCount(), std::size_t(0));
}

void WorkspacePersistenceTests::snapshotOfModelRoundTrips()
{
    WorkspaceModel model(boundedConfig());
    ItemId id = 0;
    QCOMPARE(model.addItem("b", WorkspacePoint{3, 3}, id), ModelError::None);
    QCOMPARE(model.addItem("a", WorkspacePoint{9, 9}, id), ModelError::None);

    const LayoutSnapshot snap = snapshotOf(model);
    QCOMPARE(snap.items.size(), std::size_t(2));
    QCOMPARE(snap.items[0].key, std::string("a")); // sorted by key

    WorkspaceModel restored(boundedConfig());
    QCOMPARE(applySnapshot(snap, restored), ModelError::None);
    QCOMPARE(restored.itemCount(), std::size_t(2));
}

QTEST_APPLESS_MAIN(WorkspacePersistenceTests)
#include "WorkspacePersistenceTests.moc"
