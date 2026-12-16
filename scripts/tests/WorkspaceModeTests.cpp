#include "workspace/viewport/ViewportModeController.h"

#include <QtTest>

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

// Fake shell boundary: counts every call so tests can assert zero icon writes.
class FakeIconWriter : public IconWriter {
public:
    int calls = 0;
    void writeIconLayout(const std::string&) override { ++calls; }
};

const ViewportMode kAllModes[] = {ViewportMode::Independent, ViewportMode::Connected, ViewportMode::Hybrid};

} // namespace

class WorkspaceModeTests : public QObject {
    Q_OBJECT
private slots:
    void startsIndependent()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController ctl(makeConfig(), topo, views, icons);
        QCOMPARE(ctl.mode(), ViewportMode::Independent);
        QVERIFY(!ctl.hasIndependentSnapshot());
        QCOMPARE(icons.calls, 0);
    }

    void everyModeSwitchMakesZeroIconWrites()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController ctl(makeConfig(), topo, views, icons);
        views.sync({screen("A", 1920, 1080, true), screen("B", 1280, 1024)});

        int switches = 0;
        for (ViewportMode from : kAllModes) {
            for (ViewportMode to : kAllModes) {
                if (from == to) {
                    continue;
                }
                // Walk into `from`, then switch to `to`, so every ordered pair is exercised.
                ctl.setMode(from);
                QVERIFY(ctl.setMode(to));
                ++switches;
            }
        }
        QCOMPARE(switches, 6);
        QCOMPARE(icons.calls, 0);
    }

    void sameModeIsNoOp()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController ctl(makeConfig(), topo, views, icons);
        QVERIFY(!ctl.setMode(ViewportMode::Independent));
        QVERIFY(!ctl.hasIndependentSnapshot());
        QCOMPARE(icons.calls, 0);
    }

    void switchingBackToIndependentRestoresRecords()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController ctl(makeConfig(), topo, views, icons);

        // Surface 800x400 at zoom 1.5 shows about 533x267 units, so centre (300, 200) is valid.
        views.sync({screen("A", 800, 400, true), screen("B", 800, 400)});
        views.record("A")->camera.setZoom(1.5);
        views.record("A")->camera.setCenter(300.0, 200.0);
        views.record("B")->camera.setZoom(0.75);

        QVERIFY(ctl.setMode(ViewportMode::Connected));
        QVERIFY(ctl.hasIndependentSnapshot());

        // Connected mode drives the shared camera; the per-monitor records are not touched.
        ctl.sharedCamera().setSurface(1920, 1080);
        ctl.sharedCamera().setCenter(10.0, 10.0);
        ctl.sharedCamera().setZoom(2.0);
        // Simulate a record being changed while not in Independent.
        views.record("A")->camera.setCenter(50.0, 50.0);
        views.record("A")->camera.setZoom(0.5);

        QVERIFY(ctl.setMode(ViewportMode::Hybrid));
        QVERIFY(ctl.setMode(ViewportMode::Independent));

        const MonitorViewportRecord* a = views.record("A");
        const MonitorViewportRecord* b = views.record("B");
        QVERIFY(a != nullptr);
        QVERIFY(b != nullptr);
        QCOMPARE(a->camera.zoom(), 1.5);
        QCOMPARE(a->camera.centerX(), 300.0);
        QCOMPARE(a->camera.centerY(), 200.0);
        QCOMPARE(a->camera.surfaceWidth(), 800);
        QCOMPARE(b->camera.zoom(), 0.75);
        QCOMPARE(icons.calls, 0);
    }

    void topologyChangeIsDebouncedAndWritesNoIcons()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController ctl(makeConfig(), topo, views, icons);

        ctl.notifyTopology({screen("A", 1920, 1080, true)}, 0);
        QVERIFY(!ctl.pollTopology(MonitorTopologyManager::kDebounceMs - 1));
        QCOMPARE(views.recordCount(), std::size_t(0));

        QVERIFY(ctl.pollTopology(MonitorTopologyManager::kDebounceMs));
        QCOMPARE(views.recordCount(), std::size_t(1));
        QVERIFY(views.isConnected("A"));
        QCOMPARE(icons.calls, 0);
    }

    void restoreAfterTopologyChangeKeepsRecordsOfUnpluggedMonitor()
    {
        MonitorTopologyManager topo;
        MonitorViewportManager views(makeConfig());
        FakeIconWriter icons;
        ViewportModeController ctl(makeConfig(), topo, views, icons);

        ctl.notifyTopology({screen("A", 800, 400, true), screen("B", 800, 400)}, 0);
        QVERIFY(ctl.pollTopology(MonitorTopologyManager::kDebounceMs));
        views.record("B")->camera.setZoom(1.5);

        QVERIFY(ctl.setMode(ViewportMode::Connected));
        // B is unplugged while Connected.
        ctl.notifyTopology({screen("A", 800, 400, true)}, 1000);
        QVERIFY(ctl.pollTopology(1000 + MonitorTopologyManager::kDebounceMs));
        QVERIFY(!views.isConnected("B"));

        QVERIFY(ctl.setMode(ViewportMode::Independent));
        QVERIFY(views.hasRecord("B"));
        QCOMPARE(views.record("B")->camera.zoom(), 1.5);
        QCOMPARE(icons.calls, 0);
    }
};

QTEST_APPLESS_MAIN(WorkspaceModeTests)
#include "WorkspaceModeTests.moc"
