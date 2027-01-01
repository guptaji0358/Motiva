#include "workspace/PositionRestorer.h"

#include <QTemporaryDir>
#include <QtTest>

#include <map>
#include <string>
#include <vector>

using namespace motiva::workspace;

namespace {

// In-memory desktop: no Win32. `down` simulates a missing shell view.
class FakePort final : public IShellPort {
public:
    std::map<std::string, ShellPoint> items;
    int shellCalls = 0;
    int writes = 0;
    std::vector<std::string> written;
    bool down = false;
    bool autoArrange = false;
    bool stubborn = false;   // writes succeed but do not move anything

    ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out) override
    {
        ++shellCalls;
        out.clear();
        if (down) return {ShellStatus::NotReady, 0};
        for (const auto& [key, pos] : items) out.push_back(ShellItemSnapshot{key, pos, true});
        return {};
    }
    ShellCallResult readPosition(const std::string& key, ShellPoint& out, bool& known) override
    {
        ++shellCalls;
        const auto it = items.find(key);
        known = it != items.end();
        if (known) out = it->second;
        return {};
    }
    ShellCallResult writePosition(const std::string& key, ShellPoint target) override
    {
        ++shellCalls;
        ++writes;
        written.push_back(key);
        if (!stubborn) items[key] = target;
        return {};
    }
    bool autoArrangeEnabled() override { return autoArrange; }
    bool alignToGridEnabled() override { return false; }
    DesktopMetrics desktopMetrics() override { return {ShellPoint{0, 0}, 1920, 1080}; }
};

class FakeStore final : public IWrittenPositionStore {
public:
    LayoutSnapshot stored;
    LayoutSnapshot load() override { return stored; }
    bool save(const LayoutSnapshot& s) override { stored = s; return true; }
};

RestoreOptions enabled()
{
    RestoreOptions o;
    o.featureEnabled = true;
    return o;
}

// Ticks every second over [from, to].
void run(PositionRestorer& r, std::int64_t from, std::int64_t to)
{
    for (std::int64_t t = from; t <= to; t += 1000) r.tick(t);
}

// "a" and "b" are positioned by the app; "user" never is.
void place(FakePort& port, PositionRestorer& r)
{
    port.items = {{"a", {10, 10}}, {"b", {20, 20}}, {"user", {30, 30}}};
    const auto results = r.apply({{"a", {500, 100}}, {"b", {500, 200}}});
    QCOMPARE(results.size(), std::size_t(2));
    QVERIFY(results[0].outcome == WriteOutcome::Ok && results[1].outcome == WriteOutcome::Ok);
}

// What a forced restart does: every position back to the default column.
void resetPositions(FakePort& port)
{
    port.items = {{"a", {0, 0}}, {"b", {0, 100}}, {"user", {0, 200}}};
    port.writes = 0;
    port.written.clear();
}

} // namespace

class WorkspaceRestoreTests : public QObject {
    Q_OBJECT
private slots:
    void restoresOnlyWrittenItemsAfterTaskbarCreated()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        resetPositions(port);

        r.onExplorerRestarted(0);
        run(r, 1000, 3000);
        QCOMPARE(port.writes, 0);   // still settling
        run(r, 4000, 12000);

        QCOMPARE(port.writes, 2);
        QVERIFY((port.items["a"] == ShellPoint{500, 100}));
        QVERIFY((port.items["b"] == ShellPoint{500, 200}));
        QVERIFY((port.items["user"] == ShellPoint{0, 200}));
        QVERIFY(!r.restoring());
    }

    void failedSnapshotAloneTriggersRestore()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        r.tick(0);

        port.down = true;
        r.tick(1000);
        QVERIFY(r.restoring());
        resetPositions(port);
        port.down = false;
        run(r, 2000, 12000);

        QVERIFY((port.items["a"] == ShellPoint{500, 100}));
        QCOMPARE(r.liveCount(), std::size_t(2));
    }

    void itemMovedByTheUserIsForgotten()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        port.items["a"] = {900, 900};
        r.tick(0);
        QCOMPARE(r.liveCount(), std::size_t(1));
        QCOMPARE(store.stored.items.size(), std::size_t(1));

        resetPositions(port);
        r.onExplorerRestarted(1000);
        run(r, 2000, 12000);
        QCOMPARE(port.written, std::vector<std::string>{"b"});
    }

    void missingItemDoesNotBlockTheOthersAndStaysStored()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        resetPositions(port);
        port.items.erase("a");

        r.onExplorerRestarted(0);
        run(r, 1000, 9000);
        QCOMPARE(port.writes, 0);   // waiting for "a"
        run(r, 10000, 20000);

        QCOMPARE(port.written, std::vector<std::string>{"b"});
        QCOMPARE(store.stored.items.size(), std::size_t(2));
    }

    void writesThatDoNotStickStopAfterMaxPasses()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        resetPositions(port);
        port.stubborn = true;

        r.onExplorerRestarted(0);
        run(r, 1000, 60000);

        QCOMPARE(port.writes, 6);   // 3 passes x 2 items
        QCOMPARE(r.liveCount(), std::size_t(0));
        QCOMPARE(store.stored.items.size(), std::size_t(2));
    }

    void shellNeverReadyGivesUpUntilTheNextRestart()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        resetPositions(port);
        port.down = true;
        r.onExplorerRestarted(0);
        run(r, 1000, 40000);

        port.down = false;
        run(r, 41000, 60000);
        QCOMPARE(port.writes, 0);

        r.onExplorerRestarted(61000);
        run(r, 62000, 75000);
        QCOMPARE(port.writes, 2);
    }

    void startupNeverWritesAndOnlyMatchingRecordsBecomeLive()
    {
        FakePort port;
        FakeStore store;
        store.stored.items = {{"a", {500, 100}}, {"b", {500, 200}}};
        port.items = {{"a", {500, 100}}, {"b", {1, 1}}};
        PositionRestorer r(port, store, enabled());
        run(r, 0, 20000);

        QCOMPARE(port.writes, 0);
        QCOMPARE(r.liveCount(), std::size_t(1));
        QCOMPARE(store.stored.items.size(), std::size_t(2));
    }

    void nothingRecordedMeansNoShellCall()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        r.onExplorerRestarted(0);
        run(r, 1000, 20000);
        QCOMPARE(port.shellCalls, 0);
    }

    void featureOffMakesNoShellCall()
    {
        FakePort port;
        FakeStore store;
        store.stored.items = {{"a", {500, 100}}};
        PositionRestorer r(port, store, RestoreOptions{});
        r.onExplorerRestarted(0);
        run(r, 1000, 20000);
        const auto results = r.apply({{"a", {1, 1}}});
        QVERIFY(results[0].outcome == WriteOutcome::FeatureDisabled);
        QCOMPARE(port.shellCalls, 0);
    }

    void autoArrangeBlocksTheRestore()
    {
        FakePort port;
        FakeStore store;
        PositionRestorer r(port, store, enabled());
        place(port, r);
        resetPositions(port);
        port.autoArrange = true;
        r.onExplorerRestarted(0);
        run(r, 1000, 60000);
        QCOMPARE(port.writes, 0);
        QCOMPARE(store.stored.items.size(), std::size_t(2));
    }

    void recordSurvivesThroughThePersistenceInterface()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FakePort port;
        port.items = {{"a", {10, 10}}};
        {
            RecoveryPositionStore store(dir.path());
            PositionRestorer r(port, store, enabled());
            const auto results = r.apply({{"a", {500, 100}}});
            QVERIFY(results[0].outcome == WriteOutcome::Ok);
        }
        RecoveryPositionStore store(dir.path());
        PositionRestorer r(port, store, enabled());
        r.tick(0);
        QCOMPARE(r.liveCount(), std::size_t(1));
    }
};

QTEST_GUILESS_MAIN(WorkspaceRestoreTests)
#include "WorkspaceRestoreTests.moc"
