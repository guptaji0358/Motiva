#include "workspace/viewport/ViewportCamera.h"

#include <QtTest>

#include <cmath>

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

constexpr double kEps = 1e-9;

} // namespace

class WorkspaceViewportTests : public QObject {
    Q_OBJECT
private slots:
    void startsCentredOnBounds()
    {
        ViewportCamera cam(makeConfig());
        QCOMPARE(cam.centerX(), 500.0);
        QCOMPARE(cam.centerY(), 250.0);
        QCOMPARE(cam.zoom(), 1.0);
    }

    void surfaceRejectsNonPositiveSize()
    {
        ViewportCamera cam(makeConfig());
        QVERIFY(!cam.setSurface(0, 600));
        QVERIFY(!cam.setSurface(800, -1));
        QCOMPARE(cam.surfaceWidth(), 0);
        QCOMPARE(cam.aspect(), 0.0);
        QVERIFY(cam.setSurface(800, 600));
        QCOMPARE(cam.surfaceWidth(), 800);
        QCOMPARE(cam.surfaceHeight(), 600);
    }

    void aspectIsWidthOverHeight()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(1920, 1080);
        QVERIFY(std::abs(cam.aspect() - 16.0 / 9.0) < kEps);
    }

    void zoomClampsToConfiguredRange()
    {
        ViewportCamera cam(makeConfig());
        QCOMPARE(cam.setZoom(10.0), 2.0);
        QCOMPARE(cam.setZoom(0.01), 0.5);
        QCOMPARE(cam.setZoom(1.5), 1.5);
    }

    void zoomIgnoresNonFiniteOrNonPositive()
    {
        ViewportCamera cam(makeConfig());
        cam.setZoom(1.5);
        QCOMPARE(cam.setZoom(0.0), 1.5);
        QCOMPARE(cam.setZoom(-2.0), 1.5);
        QCOMPARE(cam.setZoom(std::nan("")), 1.5);
        QCOMPARE(cam.setZoom(INFINITY), 1.5);
    }

    void visibleRectSizeFollowsZoomAndSurface()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400);
        cam.setZoom(2.0);
        const ViewRect r = cam.visibleRect();
        QCOMPARE(r.w, 400.0);
        QCOMPARE(r.h, 200.0);
        QVERIFY(std::abs(r.x - (cam.centerX() - 200.0)) < kEps);
        QVERIFY(std::abs(r.y - (cam.centerY() - 100.0)) < kEps);
    }

    void centreClampsToBoundsAtEdges()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400); // zoom 1: visible 800 x 400
        cam.setCenter(-5000, -5000);
        QCOMPARE(cam.centerX(), 400.0); // 0 + 800/2
        QCOMPARE(cam.centerY(), 200.0); // 0 + 400/2
        cam.setCenter(5000, 5000);
        QCOMPARE(cam.centerX(), 600.0); // 1000 - 400
        QCOMPARE(cam.centerY(), 300.0); // 500 - 200
    }

    void viewRectStaysInsideBounds()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400);
        cam.setZoom(1.0);
        cam.pan(-100000, 100000);
        const ViewRect r = cam.visibleRect();
        QVERIFY(r.x >= -kEps);
        QVERIFY(r.y >= -kEps);
        QVERIFY(r.x + r.w <= 1000.0 + kEps);
        QVERIFY(r.y + r.h <= 500.0 + kEps);
    }

    void viewLargerThanBoundsIsCentred()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(3000, 2000); // zoom 1 view is larger than 1000 x 500
        cam.setCenter(0, 0);
        QCOMPARE(cam.centerX(), 500.0);
        QCOMPARE(cam.centerY(), 250.0);
    }

    void panConvertsPixelsByZoom()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400);
        cam.setCenter(500, 250);
        cam.setZoom(2.0);
        cam.pan(100, 0); // 100 px at zoom 2 = 50 workspace units; content moves right, view moves left
        QVERIFY(std::abs(cam.centerX() - 450.0) < kEps);
        QVERIFY(std::abs(cam.centerY() - 250.0) < kEps);
    }

    void zoomAtKeepsAnchorFixedInInterior()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400);
        cam.setCenter(500, 250);
        const double anchorX = 600, anchorY = 100;
        // Workspace point under the anchor before the zoom.
        const double before = cam.centerX() + (anchorX - 400.0) / cam.zoom();
        const double beforeY = cam.centerY() + (anchorY - 200.0) / cam.zoom();
        cam.zoomAt(1.5, anchorX, anchorY); // zoom 1.0 -> 1.5
        QCOMPARE(cam.zoom(), 1.5);
        const double after = cam.centerX() + (anchorX - 400.0) / cam.zoom();
        const double afterY = cam.centerY() + (anchorY - 200.0) / cam.zoom();
        QVERIFY(std::abs(before - after) < kEps);
        QVERIFY(std::abs(beforeY - afterY) < kEps);
    }

    void zoomAtClampsZoomAndIgnoresNoOp()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400);
        cam.zoomAt(100.0, 400, 200); // clamps to maxZoom 2.0
        QCOMPARE(cam.zoom(), 2.0);
        cam.zoomAt(10.0, 400, 200); // already at max: no change
        QCOMPARE(cam.zoom(), 2.0);
        cam.zoomAt(0.0, 400, 200);  // invalid factor: ignored
        QCOMPARE(cam.zoom(), 2.0);
    }

    void zoomAtWithoutSurfaceIsIgnored()
    {
        ViewportCamera cam(makeConfig());
        cam.zoomAt(1.5, 10, 10);
        QCOMPARE(cam.zoom(), 1.0);
    }

    void zoomOutBelowViewSizeStillStaysInBounds()
    {
        ViewportCamera cam(makeConfig());
        cam.setSurface(800, 400);
        cam.setCenter(0, 0);
        cam.zoomAt(0.5, 0, 0); // zoom 0.5: visible 1600 x 800 is larger than bounds
        QCOMPARE(cam.zoom(), 0.5);
        QCOMPARE(cam.centerX(), 500.0);
        QCOMPARE(cam.centerY(), 250.0);
    }

    void invalidConfigFallsBackToDefaults()
    {
        CameraConfig c;
        c.bounds = WorkspaceBounds{0, 0, 99, 99};
        c.minZoom = -1.0;
        c.maxZoom = 0.0;
        ViewportCamera cam(c);
        QCOMPARE(cam.setZoom(0.1), 0.25);
        QCOMPARE(cam.setZoom(100.0), 4.0);
    }
};

QTEST_APPLESS_MAIN(WorkspaceViewportTests)
#include "WorkspaceViewportTests.moc"
