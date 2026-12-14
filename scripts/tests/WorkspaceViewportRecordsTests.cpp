#include "workspace/viewport/MonitorViewportManager.h"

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

} // namespace

class WorkspaceViewportRecordsTests : public QObject {
    Q_OBJECT
private slots:
    void firstSyncCreatesDefaultRecordPerMonitor()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 1920, 1080, true), screen("B", 1280, 1024)});
        QCOMPARE(mgr.recordCount(), std::size_t(2));
        const MonitorViewportRecord* a = mgr.record("A");
        QVERIFY(a != nullptr);
        QCOMPARE(a->camera.centerX(), 500.0);
        QCOMPARE(a->camera.centerY(), 250.0);
        QCOMPARE(a->camera.zoom(), 1.0);
        QCOMPARE(a->camera.surfaceWidth(), 1920);
        QVERIFY(mgr.isConnected("A"));
    }

    void unplugKeepsRecordAndReplugRestoresIt()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 400), screen("B", 800, 400)});
        mgr.record("B")->camera.setZoom(1.5);
        mgr.record("B")->camera.setCenter(300.0, 200.0);

        mgr.sync({screen("A", 800, 400)}); // B unplugged
        QVERIFY(mgr.hasRecord("B"));
        QVERIFY(!mgr.isConnected("B"));
        QCOMPARE(mgr.record("B")->camera.zoom(), 1.5);

        mgr.sync({screen("A", 800, 400), screen("B", 800, 400)}); // B replugged, same ID
        QVERIFY(mgr.isConnected("B"));
        QCOMPARE(mgr.recordCount(), std::size_t(2));
        QCOMPARE(mgr.record("B")->camera.zoom(), 1.5);
        QCOMPARE(mgr.record("B")->camera.centerX(), 300.0);
        QCOMPARE(mgr.record("B")->camera.centerY(), 200.0);
    }

    void monitorsKeepIndependentState()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 1000, 500), screen("B", 1000, 500)});
        mgr.record("A")->camera.setZoom(2.0);
        mgr.record("B")->camera.setZoom(0.5);
        QCOMPARE(mgr.record("A")->camera.zoom(), 2.0);
        QCOMPARE(mgr.record("B")->camera.zoom(), 0.5);
    }

    void resolutionChangeKeepsZoomAndCentreWhenInsideBounds()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 400)});
        mgr.record("A")->camera.setZoom(1.0);
        mgr.record("A")->camera.setCenter(400.0, 250.0);

        mgr.sync({screen("A", 700, 380)}); // smaller view, centre still valid
        const MonitorViewportRecord* a = mgr.record("A");
        QCOMPARE(a->camera.zoom(), 1.0);
        QCOMPARE(a->camera.centerX(), 400.0);
        QCOMPARE(a->camera.centerY(), 250.0);
        QCOMPARE(a->camera.surfaceWidth(), 700);
    }

    void resolutionChangeReclampsCentreToBounds()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 500)});
        mgr.record("A")->camera.setCenter(0.0, 250.0); // clamped to the left edge
        QCOMPARE(mgr.record("A")->camera.centerX(), 400.0);

        // Doubling the surface width at zoom 1 makes the view 2000 wide; the bounds are 1000
        // wide, so the centre is pinned to the middle. Zoom is still 1.
        mgr.sync({screen("A", 2000, 500)});
        QCOMPARE(mgr.record("A")->camera.zoom(), 1.0);
        QCOMPARE(mgr.record("A")->camera.centerX(), 500.0);
    }

    void serializeRoundTripPreservesRecords()
    {
        MonitorViewportManager src(makeConfig());
        src.sync({screen("DISPLAY 1=x%", 400, 300, true), screen("B", 1280, 1024)});
        src.record("DISPLAY 1=x%")->camera.setZoom(1.25);
        src.record("DISPLAY 1=x%")->camera.setCenter(333.3333333333, 200.0);
        const std::string text = src.serialize();

        MonitorViewportManager dst(makeConfig());
        const RestoreReport rep = dst.restore(text, {screen("DISPLAY 1=x%", 400, 300, true), screen("B", 1280, 1024)});
        QVERIFY(rep.headerValid);
        QCOMPARE(rep.loaded, std::size_t(2));
        QCOMPARE(rep.resetToDefault, std::size_t(0));
        const MonitorViewportRecord* r = dst.record("DISPLAY 1=x%");
        QVERIFY(r != nullptr);
        QCOMPARE(r->camera.zoom(), 1.25);
        QCOMPARE(r->camera.centerX(), 333.3333333333);
        QCOMPARE(r->camera.centerY(), 200.0);
        QCOMPARE(r->camera.surfaceWidth(), 400);
    }

    void corruptRecordResetsOnlyThatMonitorToDefault()
    {
        const std::string text =
            std::string(MonitorViewportManager::kFormatHeader) + "\n"
            "record monitorId=A centerX=300 centerY=200 zoom=1.5 surfaceWidth=800 surfaceHeight=600\n"
            "record monitorId=B centerX=nan centerY=200 zoom=1.5 surfaceWidth=800 surfaceHeight=600\n";
        MonitorViewportManager mgr(makeConfig());
        const RestoreReport rep = mgr.restore(text, {screen("A", 800, 600), screen("B", 800, 600)});
        QCOMPARE(rep.loaded, std::size_t(1));
        QCOMPARE(rep.resetToDefault, std::size_t(1));
        QCOMPARE(mgr.record("A")->camera.zoom(), 1.5);
        QCOMPARE(mgr.record("B")->camera.zoom(), 1.0);
        QCOMPARE(mgr.record("B")->camera.centerX(), 500.0);
        QCOMPARE(mgr.record("B")->camera.centerY(), 250.0);
    }

    void corruptFieldsAreDetected()
    {
        const char* bad[] = {
            "record monitorId=A centerX=1 centerY=2 zoom=0 surfaceWidth=1 surfaceHeight=1",   // zero zoom
            "record monitorId=A centerX=1 centerY=2 zoom=1 surfaceWidth=-5 surfaceHeight=1",  // negative size
            "record monitorId=A centerX=1 centerY=2 zoom=1 surfaceWidth=1",                    // missing field
            "record monitorId=A centerX=1 centerX=1 centerY=2 zoom=1 surfaceWidth=1 surfaceHeight=1", // duplicate
            "record monitorId=A centerX=1 centerY=2 zoom=1 surfaceWidth=1 surfaceHeight=1 extra=9",   // unknown field
            "record monitorId=A%ZZ centerX=1 centerY=2 zoom=1 surfaceWidth=1 surfaceHeight=1",        // bad escape
            "record monitorId= centerX=1 centerY=2 zoom=1 surfaceWidth=1 surfaceHeight=1",            // empty id
            "record monitorId=A centerX=1x centerY=2 zoom=1 surfaceWidth=1 surfaceHeight=1",          // trailing junk
        };
        for (const char* line : bad) {
            const std::string text = std::string(MonitorViewportManager::kFormatHeader) + "\n" + line + "\n";
            MonitorViewportManager mgr(makeConfig());
            const RestoreReport rep = mgr.restore(text, {});
            QCOMPARE(rep.loaded, std::size_t(0));
        }
    }

    void wrongHeaderResetsEveryConnectedMonitor()
    {
        MonitorViewportManager mgr(makeConfig());
        const RestoreReport rep = mgr.restore("garbage\nrecord monitorId=A centerX=1 centerY=1 zoom=2 surfaceWidth=1 surfaceHeight=1\n",
                                              {screen("A", 800, 600, true), screen("B", 800, 600)});
        QVERIFY(!rep.headerValid);
        QCOMPARE(rep.loaded, std::size_t(0));
        QCOMPARE(rep.resetToDefault, std::size_t(2));
        QCOMPARE(mgr.record("A")->camera.zoom(), 1.0);
        QCOMPARE(mgr.record("A")->camera.centerX(), 500.0);
    }

    void neverSetSurfaceRoundTripsAsUnset()
    {
        MonitorViewportManager src(makeConfig());
        src.sync({screen("A", 0, 600)}); // zero width: surface stays unset, not corrupt
        const std::string text = src.serialize();
        MonitorViewportManager dst(makeConfig());
        const RestoreReport rep = dst.restore(text, {});
        QCOMPARE(rep.loaded, std::size_t(1));
        QCOMPARE(rep.resetToDefault, std::size_t(0));
        QCOMPARE(dst.record("A")->camera.surfaceWidth(), 0);
    }
};

QTEST_APPLESS_MAIN(WorkspaceViewportRecordsTests)
#include "WorkspaceViewportRecordsTests.moc"
