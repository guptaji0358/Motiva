#include "workspace/viewport/IndependentViewportController.h"

#include <QtTest>

#include <string>
#include <vector>

using namespace motiva::workspace;
using namespace motiva::workspace::viewport;

namespace {

CameraConfig makeConfig()
{
    CameraConfig c;
    c.bounds = WorkspaceBounds{0, 0, 999, 499}; // 1000 x 500 workspace units
    c.minZoom = 0.5;
    c.maxZoom = 2.0;
    return c;
}

ScreenInfo screen(const std::string& id, int w, int h, bool primary = false)
{
    ScreenInfo s;
    s.id = id;
    s.width = w;
    s.height = h;
    s.primary = primary;
    return s;
}

// Fake ambient sink: records every call in order so tests can count per monitor.
class FakeAmbientSceneSink : public AmbientSceneSink {
public:
    struct Call {
        bool isSet = false; // true = setViewport, false = removeViewport
        std::string monitorId;
        ViewRect rect;
    };
    std::vector<Call> calls;

    void setViewport(const std::string& monitorId, const ViewRect& rect) override
    {
        calls.push_back(Call{true, monitorId, rect});
    }
    void removeViewport(const std::string& monitorId) override
    {
        calls.push_back(Call{false, monitorId, ViewRect{}});
    }

    int sets(const std::string& id) const
    {
        int n = 0;
        for (const auto& c : calls) {
            if (c.isSet && c.monitorId == id) ++n;
        }
        return n;
    }
    int removes(const std::string& id) const
    {
        int n = 0;
        for (const auto& c : calls) {
            if (!c.isSet && c.monitorId == id) ++n;
        }
        return n;
    }
    void clear() { calls.clear(); }
};

// Fake shell boundary: counts every call so tests can assert zero icon writes.
class FakeIconWriter : public IconWriter {
public:
    int calls = 0;
    void writeIconLayout(const std::string&) override { ++calls; }
};

} // namespace

class WorkspaceIndependentTests : public QObject {
    Q_OBJECT
private slots:
    void feedsOnlyConnectedMonitorsThroughSink()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        views.sync({screen("A", 1920, 1080, true), screen("B", 1280, 1024)});
        ind.syncAll();

        QCOMPARE(sink.sets("A"), 1);
        QCOMPARE(sink.sets("B"), 1);
        QCOMPARE(ind.fedCount(), std::size_t(2));
        QCOMPARE(icons.calls, 0);
    }

    void sinkReceivesTheRecordsVisibleRect()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        views.sync({screen("A", 800, 400, true)});
        views.record("A")->camera.setZoom(1.5);
        views.record("A")->camera.setCenter(300.0, 200.0);
        ind.syncAll();

        QCOMPARE(sink.calls.size(), std::size_t(1));
        const ViewRect expected = views.record("A")->camera.visibleRect();
        QCOMPARE(sink.calls[0].rect.x, expected.x);
        QCOMPARE(sink.calls[0].rect.y, expected.y);
        QCOMPARE(sink.calls[0].rect.w, expected.w);
        QCOMPARE(sink.calls[0].rect.h, expected.h);
    }

    void unchangedRecordsAreNotResent()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        views.sync({screen("A", 800, 400, true)});
        ind.syncAll();
        ind.syncAll();
        ind.recordChanged("A");
        QCOMPARE(sink.sets("A"), 1);
    }

    void recordChangeUpdatesOnlyThatMonitorsEntry()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        views.sync({screen("A", 800, 400, true), screen("B", 800, 400)});
        ind.syncAll();
        sink.clear();

        views.record("A")->camera.setCenter(100.0, 100.0);
        ind.recordChanged("A");

        QCOMPARE(sink.sets("A"), 1);
        QCOMPARE(sink.sets("B"), 0);
        QCOMPARE(sink.calls.size(), std::size_t(1));
        QCOMPARE(sink.calls[0].rect.x, views.record("A")->camera.visibleRect().x);
        QCOMPARE(icons.calls, 0);
    }

    void disconnectedMonitorStopsBeingFed()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        views.sync({screen("A", 800, 400, true), screen("B", 800, 400)});
        ind.syncAll();
        sink.clear();

        // B is unplugged.
        views.sync({screen("A", 800, 400, true)});
        ind.syncAll();
        QCOMPARE(sink.removes("B"), 1);
        QCOMPARE(sink.sets("B"), 0);
        QCOMPARE(ind.fedCount(), std::size_t(1));

        // A record change for B while it is disconnected must not feed the sink.
        views.record("B")->camera.setCenter(50.0, 50.0);
        ind.recordChanged("B");
        QCOMPARE(sink.sets("B"), 0);
        QCOMPARE(sink.removes("B"), 1);

        // A syncAll while B is still gone sends nothing for B.
        ind.syncAll();
        QCOMPARE(sink.sets("B"), 0);
        QCOMPARE(icons.calls, 0);
    }

    void replugResumesFeedingTheSameMonitor()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        views.sync({screen("A", 800, 400, true), screen("B", 800, 400)});
        ind.syncAll();
        views.sync({screen("A", 800, 400, true)});
        ind.syncAll();
        sink.clear();

        views.sync({screen("A", 800, 400, true), screen("B", 800, 400)});
        ind.syncAll();
        QCOMPARE(sink.sets("B"), 1);
        QCOMPARE(sink.sets("A"), 0); // A was already fed and is unchanged
        QCOMPARE(ind.fedCount(), std::size_t(2));
    }

    void nonIndependentModeFeedsNothingAndClearsSink()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);

        // Re-entering Independent restores against the committed topology, so commit it first.
        const std::vector<ScreenInfo> screens = {screen("A", 800, 400, true), screen("B", 800, 400)};
        mode.notifyTopology(screens, 0);
        QVERIFY(mode.pollTopology(MonitorTopologyManager::kDebounceMs));
        ind.syncAll();
        sink.clear();

        QVERIFY(mode.setMode(ViewportMode::Connected));
        ind.syncAll();
        QCOMPARE(sink.removes("A"), 1);
        QCOMPARE(sink.removes("B"), 1);
        QCOMPARE(ind.fedCount(), std::size_t(0));

        // While not Independent, record changes do not reach the sink.
        sink.clear();
        views.record("A")->camera.setCenter(10.0, 10.0);
        ind.recordChanged("A");
        ind.syncAll();
        QCOMPARE(sink.calls.size(), std::size_t(0));

        // Back in Independent, the sink is fed again.
        QVERIFY(mode.setMode(ViewportMode::Independent));
        ind.syncAll();
        QCOMPARE(sink.sets("A"), 1);
        QCOMPARE(sink.sets("B"), 1);
        QCOMPARE(icons.calls, 0);
    }

    void everyModeSwitchMakesZeroIconWrites()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController mode(makeConfig(), topo, views, icons);
        FakeAmbientSceneSink sink;
        IndependentViewportController ind(mode, views, sink);
        views.sync({screen("A", 1920, 1080, true), screen("B", 1280, 1024)});

        const ViewportMode all[] = {ViewportMode::Independent, ViewportMode::Connected, ViewportMode::Hybrid};
        for (ViewportMode from : all) {
            for (ViewportMode to : all) {
                if (from == to) continue;
                mode.setMode(from);
                ind.syncAll();
                QVERIFY(mode.setMode(to));
                ind.syncAll();
            }
        }
        QCOMPARE(icons.calls, 0);
    }
};

QTEST_APPLESS_MAIN(WorkspaceIndependentTests)
#include "WorkspaceIndependentTests.moc"
