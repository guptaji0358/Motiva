// M05-T01: AmbientSceneEngine unit tests (pure data, no drawing, no Win32).

#include "workspace/ambient/AmbientSceneEngine.h"

#include <QtTest>

using namespace motiva::workspace;
using namespace motiva::workspace::ambient;
using namespace motiva::workspace::organization;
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

WorkspaceBounds rect(int minX, int minY, int maxX, int maxY)
{
    return WorkspaceBounds{minX, minY, maxX, maxY};
}

} // namespace

class WorkspaceAmbientTests : public QObject {
    Q_OBJECT
private slots:
    // Monitor 1000x500 px at zoom 1 shows the whole 1000x500 workspace.
    // A region fully inside the view maps to an outline offset by its workspace position.
    void regionFullyInsideViewIsNotClipped()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 1000, 500, true)});
        SpatialRegionManager regions;
        RegionResult r = regions.create("Inside", rect(100, 100, 200, 200));
        QVERIFY(r.ok());

        const AmbientScene scene = AmbientSceneEngine::buildScene(mgr, regions, screen("A", 1000, 500, true));
        QCOMPARE(scene.monitorId, std::string("A"));
        QCOMPARE(scene.widthPx, 1000);
        QCOMPARE(scene.heightPx, 500);
        QVERIFY(scene.hasViewport);
        QCOMPARE(scene.visible.x, 0.0);
        QCOMPARE(scene.visible.y, 0.0);
        QCOMPARE(scene.visible.w, 1000.0);
        QCOMPARE(scene.visible.h, 500.0);

        QCOMPARE(scene.regions.size(), std::size_t(1));
        const AmbientRegion& item = scene.regions[0];
        QCOMPARE(item.id, r.id);
        QCOMPARE(item.label, std::string("Inside"));
        QVERIFY(item.outline == (PixelRect{100, 100, 100, 100}));
    }

    // A region straddling the view's left/top edges is clipped to the visible rectangle.
    // Zoom 2 on an 800x400 monitor shows 400x200 workspace units; the view is at (0,0).
    void regionPartlyVisibleIsClippedToView()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 400, true)});
        MonitorViewportRecord* rec = mgr.record("A");
        QVERIFY(rec != nullptr);
        rec->camera.setZoom(2.0);
        rec->camera.setCenter(200.0, 100.0);

        SpatialRegionManager regions;
        // Straddles the view's left edge (x 0..400 visible) and top edge (y 0..200 visible).
        RegionResult r = regions.create("Partial", rect(-50, -30, 100, 80));
        QVERIFY(r.ok());

        const AmbientScene scene = AmbientSceneEngine::buildScene(mgr, regions, screen("A", 800, 400, true));
        QVERIFY(scene.hasViewport);
        QCOMPARE(scene.visible.x, 0.0);
        QCOMPARE(scene.visible.y, 0.0);
        QCOMPARE(scene.visible.w, 400.0);
        QCOMPARE(scene.visible.h, 200.0);

        QCOMPARE(scene.regions.size(), std::size_t(1));
        const AmbientRegion& item = scene.regions[0];
        QCOMPARE(item.label, std::string("Partial"));
        // Clipped region is [0,100) x [0,80) in workspace units; at zoom 2 that is 200 x 160 px.
        QVERIFY(item.outline == (PixelRect{0, 0, 200, 160}));
    }

    // A region on the right/bottom part of the view is clipped on the far edges.
    void regionClippedOnFarEdgeKeepsOnlyVisiblePart()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 400, true)});
        MonitorViewportRecord* rec = mgr.record("A");
        rec->camera.setZoom(2.0);
        rec->camera.setCenter(200.0, 100.0); // view x 0..400, y 0..200

        SpatialRegionManager regions;
        RegionResult r = regions.create("Far", rect(300, 150, 500, 300));
        QVERIFY(r.ok());

        const AmbientScene scene = AmbientSceneEngine::buildScene(mgr, regions, screen("A", 800, 400, true));
        QCOMPARE(scene.regions.size(), std::size_t(1));
        // Visible part is [300,400) x [150,200): local x 600, y 300, size 200 x 100 px.
        QVERIFY(scene.regions[0].outline == (PixelRect{600, 300, 200, 100}));
    }

    // A region outside every view is absent. Edges that only touch the view do not count.
    void regionOutsideAllViewsIsAbsent()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 400, true)});
        MonitorViewportRecord* rec = mgr.record("A");
        rec->camera.setZoom(2.0);
        rec->camera.setCenter(200.0, 100.0); // view x 0..400, y 0..200

        SpatialRegionManager regions;
        QVERIFY(regions.create("Far away", rect(600, 300, 700, 400)).ok());
        QVERIFY(regions.create("Touches right edge", rect(400, 0, 500, 100)).ok());
        QVERIFY(regions.create("Touches bottom edge", rect(0, 200, 100, 300)).ok());

        const AmbientScene scene = AmbientSceneEngine::buildScene(mgr, regions, screen("A", 800, 400, true));
        QVERIFY(scene.hasViewport);
        QVERIFY(scene.regions.empty());
    }

    // A monitor with no viewport record gets an empty scene, not an error.
    void monitorWithoutRecordGivesEmptyScene()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 800, 400, true)}); // "Z" has no record

        SpatialRegionManager regions;
        QVERIFY(regions.create("Anywhere", rect(0, 0, 100, 100)).ok());

        const AmbientScene scene = AmbientSceneEngine::buildScene(mgr, regions, screen("Z", 1920, 1080));
        QCOMPARE(scene.monitorId, std::string("Z"));
        QCOMPARE(scene.widthPx, 1920);
        QCOMPARE(scene.heightPx, 1080);
        QVERIFY(!scene.hasViewport);
        QVERIFY(scene.regions.empty());
        QCOMPARE(scene.visible.w, 0.0);
        QCOMPARE(scene.visible.h, 0.0);
    }

    // buildScenes returns one scene per unique monitor, in screen order. Duplicate IDs collapse.
    void buildScenesCoversEveryMonitorOnce()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 1000, 500, true)});
        SpatialRegionManager regions;
        QVERIFY(regions.create("R", rect(0, 0, 10, 10)).ok());

        const std::vector<AmbientScene> scenes = AmbientSceneEngine::buildScenes(
            mgr, regions, {screen("A", 1000, 500, true), screen("Z", 800, 600), screen("A", 1, 1)});
        QCOMPARE(scenes.size(), std::size_t(2));
        QCOMPARE(scenes[0].monitorId, std::string("A"));
        QCOMPARE(scenes[0].widthPx, 1000);
        QVERIFY(scenes[0].hasViewport);
        QCOMPARE(scenes[1].monitorId, std::string("Z"));
        QVERIFY(!scenes[1].hasViewport);
    }

    // Labels pass through byte-for-byte, including empty, spaces, quotes and non-ASCII.
    void labelPassesThroughUnchanged()
    {
        MonitorViewportManager mgr(makeConfig());
        mgr.sync({screen("A", 1000, 500, true)});
        SpatialRegionManager regions;
        const std::string tricky = "  Mi \"Pro\" = 100% \xE2\x80\x93 \xE6\x97\xA5\xE6\x9C\xAC  ";
        QVERIFY(regions.create(tricky, rect(0, 0, 50, 50)).ok());
        QVERIFY(regions.create("", rect(60, 0, 90, 50)).ok());

        const AmbientScene scene = AmbientSceneEngine::buildScene(mgr, regions, screen("A", 1000, 500, true));
        QCOMPARE(scene.regions.size(), std::size_t(2));
        QCOMPARE(scene.regions[0].label, tricky);
        QCOMPARE(scene.regions[1].label, std::string());
    }
};

QTEST_APPLESS_MAIN(WorkspaceAmbientTests)
#include "WorkspaceAmbientTests.moc"
