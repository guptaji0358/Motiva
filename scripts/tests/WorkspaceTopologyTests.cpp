#include "workspace/viewport/MonitorTopologyManager.h"

#include <QtTest>

#include <algorithm>

using namespace motiva::workspace::viewport;

namespace {

ScreenInfo screen(const std::string& id, int x, int y, int w, int h, double dpr = 1.0, bool primary = false)
{
    ScreenInfo s;
    s.id = id;
    s.x = x;
    s.y = y;
    s.width = w;
    s.height = h;
    s.devicePixelRatio = dpr;
    s.primary = primary;
    return s;
}

bool contains(const std::vector<std::string>& v, const std::string& id)
{
    return std::find(v.begin(), v.end(), id) != v.end();
}

const MonitorChange* changeFor(const TopologyDiff& d, const std::string& id)
{
    for (const MonitorChange& c : d.changed) {
        if (c.id == id) {
            return &c;
        }
    }
    return nullptr;
}

// Commits a snapshot through the manager at a time well past the debounce window.
std::optional<TopologyDiff> commit(MonitorTopologyManager& m, const std::vector<ScreenInfo>& s, std::int64_t& t)
{
    t += 1000;
    m.notify(s, t);
    return m.poll(t + MonitorTopologyManager::kDebounceMs);
}

} // namespace

class WorkspaceTopologyTests : public QObject {
    Q_OBJECT
private slots:
    void debounceWindowIs500ms()
    {
        QCOMPARE(MonitorTopologyManager::kDebounceMs, std::int64_t(500));
    }

    void firstSnapshotIsAddedMonitors()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("B", 1920, 0, 2560, 1440)}, t);
        QVERIFY(d.has_value());
        QCOMPARE(d->added.size(), std::size_t(2));
        QVERIFY(contains(d->added, "A"));
        QVERIFY(contains(d->added, "B"));
        QVERIFY(d->removed.empty());
        QVERIFY(d->changed.empty());
        QCOMPARE(d->currentPrimaryId, std::string("A"));
        QCOMPARE(m.committed().size(), std::size_t(2));
    }

    void addDetectsNewMonitor()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true)}, t);
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("B", 1920, 0, 1920, 1080)}, t);
        QVERIFY(d.has_value());
        QCOMPARE(d->added, std::vector<std::string>{"B"});
        QVERIFY(d->removed.empty());
        QVERIFY(!d->primarySwapped);
    }

    void removeDetectsMissingMonitor()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("B", 1920, 0, 1920, 1080)}, t);
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true)}, t);
        QVERIFY(d.has_value());
        QCOMPARE(d->removed, std::vector<std::string>{"B"});
        QVERIFY(d->added.empty());
        QCOMPARE(m.committed().size(), std::size_t(1));
    }

    void primarySwapIsReported()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("B", 1920, 0, 1920, 1080)}, t);
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, false), screen("B", 1920, 0, 1920, 1080, 1.0, true)}, t);
        QVERIFY(d.has_value());
        QVERIFY(d->primarySwapped);
        QCOMPARE(d->previousPrimaryId, std::string("A"));
        QCOMPARE(d->currentPrimaryId, std::string("B"));
        QVERIFY(d->added.empty());
        QVERIFY(d->removed.empty());
    }

    void identicalIdsCollapseToOneMonitor()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("A", 5, 5, 800, 600)}, t);
        QVERIFY(d.has_value());
        QCOMPARE(d->added, std::vector<std::string>{"A"});
        QCOMPARE(m.committed().size(), std::size_t(1));
        // First occurrence wins: the 1920x1080 primary is kept.
        QCOMPARE(m.committed()[0].width, 1920);
        QVERIFY(m.committed()[0].primary);
    }

    void dpiChangeIsReportedAsChange()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true)}, t);
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.5, true)}, t);
        QVERIFY(d.has_value());
        const MonitorChange* c = changeFor(*d, "A");
        QVERIFY(c != nullptr);
        QVERIFY(c->dpiChanged);
        QVERIFY(!c->resolutionChanged);
        QVERIFY(!c->originChanged);
        QVERIFY(d->added.empty() && d->removed.empty());
    }

    void resolutionChangeIsReportedAsChange()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true)}, t);
        auto d = commit(m, {screen("A", 0, 0, 2560, 1440, 1.0, true)}, t);
        QVERIFY(d.has_value());
        const MonitorChange* c = changeFor(*d, "A");
        QVERIFY(c != nullptr);
        QVERIFY(c->resolutionChanged);
        QVERIFY(!c->dpiChanged);
    }

    void originChangeIsReportedAsChange()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("B", 1920, 0, 1920, 1080)}, t);
        auto d = commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true), screen("B", -1920, 0, 1920, 1080)}, t);
        QVERIFY(d.has_value());
        const MonitorChange* c = changeFor(*d, "B");
        QVERIFY(c != nullptr);
        QVERIFY(c->originChanged);
        QVERIFY(!c->resolutionChanged);
        QVERIFY(!c->dpiChanged);
    }

    void duplicateEventsAreDebounced()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true)}, t);

        // Three rapid events inside the window, each with a new change, commit only once.
        m.notify({screen("A", 0, 0, 2560, 1440, 1.0, true)}, 10000);
        QVERIFY(!m.poll(10100).has_value()); // inside window: nothing yet
        m.notify({screen("A", 0, 0, 2560, 1440, 1.0, true)}, 10200);
        QVERIFY(!m.poll(10400).has_value()); // only 200 ms since last notify
        m.notify({screen("A", 0, 0, 2560, 1440, 1.25, true)}, 10300);
        QVERIFY(!m.poll(10700).has_value()); // only 400 ms since last notify
        QVERIFY(m.hasPending());

        auto d = m.poll(10300 + MonitorTopologyManager::kDebounceMs);
        QVERIFY(d.has_value());
        const MonitorChange* c = changeFor(*d, "A");
        QVERIFY(c != nullptr);
        QVERIFY(c->resolutionChanged);
        QVERIFY(c->dpiChanged);
        QVERIFY(!m.hasPending());
    }

    void identicalSnapshotAfterCommitIsNoOp()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        std::vector<ScreenInfo> s = {screen("A", 0, 0, 1920, 1080, 1.0, true)};
        commit(m, s, t);
        auto again = commit(m, s, t);
        QVERIFY(!again.has_value());
        QVERIFY(!m.hasPending());
    }

    void pollBeforeWindowDoesNotCommit()
    {
        MonitorTopologyManager m;
        m.notify({screen("A", 0, 0, 1920, 1080, 1.0, true)}, 1000);
        QVERIFY(!m.poll(1499).has_value());
        QVERIFY(m.hasPending());
        QVERIFY(m.committed().empty());
        QVERIFY(m.poll(1500).has_value());
    }

    void flushCommitsImmediately()
    {
        MonitorTopologyManager m;
        m.notify({screen("A", 0, 0, 1920, 1080, 1.0, true)}, 1000);
        auto d = m.flush();
        QVERIFY(d.has_value());
        QCOMPARE(d->added, std::vector<std::string>{"A"});
        QVERIFY(!m.flush().has_value());
    }

    void emptyTopologyRemovesEverything()
    {
        MonitorTopologyManager m;
        std::int64_t t = 0;
        commit(m, {screen("A", 0, 0, 1920, 1080, 1.0, true)}, t);
        auto d = commit(m, {}, t);
        QVERIFY(d.has_value());
        QCOMPARE(d->removed, std::vector<std::string>{"A"});
        QVERIFY(d->currentPrimaryId.empty());
        QVERIFY(d->primarySwapped);
        QVERIFY(m.committed().empty());
    }
};

QTEST_APPLESS_MAIN(WorkspaceTopologyTests)
#include "WorkspaceTopologyTests.moc"
