// M05-T03: ambient overlay pure geometry, CPU canvas rasterization, and a CPU timing of the canvas
// build (the measurement recorded in new-feature/DECISIONS.md). No Win32, no D3D, no wallpaper
// windows: the renderer hook itself needs a live DComp/D3D11 surface and is NOT RUN here.

#include "workspace/ambient/AmbientOverlayCanvas.h"
#include "workspace/ambient/AmbientOverlayGeometry.h"
#include "workspace/ambient/AmbientSceneEngine.h"

#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QtTest>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace motiva::workspace::ambient;

namespace {

AmbientScene drawableScene(int w, int h)
{
    AmbientScene s;
    s.monitorId = "mon-a";
    s.widthPx = w;
    s.heightPx = h;
    s.hasViewport = true;
    return s;
}

AmbientRegion regionAt(int id, int x, int y, int rw, int rh, const std::string& label = {})
{
    AmbientRegion r;
    r.id = static_cast<motiva::workspace::organization::RegionId>(id);
    r.label = label;
    r.outline = PixelRect{x, y, rw, rh};
    return r;
}

const QRgb kBackground = qRgb(16, 20, 28);
const QRgb kStroke = qRgb(120, 200, 255);

} // namespace

class WorkspaceAmbientOverlayTests : public QObject {
    Q_OBJECT

private slots:
    void drawableNeedsViewportAndSize()
    {
        AmbientScene none = drawableScene(1920, 1080);
        none.hasViewport = false;
        QVERIFY(!overlayIsDrawable(none));
        QVERIFY(!overlayIsDrawable(drawableScene(0, 1080)));
        QVERIFY(!overlayIsDrawable(drawableScene(1920, -1)));
        QVERIFY(overlayIsDrawable(drawableScene(1920, 1080)));
    }

    void clipKeepsInsideRectUnchanged()
    {
        const PixelRect r{10, 20, 100, 50};
        QVERIFY(clipToSurface(r, 1920, 1080) == r);
    }

    void clipTrimsOverhang()
    {
        // Overhangs on the right and bottom edges of a 200x100 surface.
        const PixelRect c = clipToSurface(PixelRect{150, 60, 100, 80}, 200, 100);
        QVERIFY(c == (PixelRect{150, 60, 50, 40}));
        // Negative origin is trimmed at zero.
        const PixelRect d = clipToSurface(PixelRect{-30, -10, 50, 40}, 200, 100);
        QVERIFY(d == (PixelRect{0, 0, 20, 30}));
    }

    void clipOfOutsideOrEmptyIsEmpty()
    {
        QVERIFY(clipToSurface(PixelRect{300, 0, 10, 10}, 200, 100) == (PixelRect{0, 0, 0, 0}));
        QVERIFY(clipToSurface(PixelRect{0, 0, 0, 10}, 200, 100) == (PixelRect{0, 0, 0, 0}));
        QVERIFY(clipToSurface(PixelRect{0, 0, -4, 10}, 200, 100) == (PixelRect{0, 0, 0, 0}));
    }

    void canvasIsNullWhenNotDrawable()
    {
        AmbientScene none = drawableScene(1920, 1080);
        none.hasViewport = false;
        QVERIFY(buildAmbientCanvas(none, 1920, 1080).isNull());
        QVERIFY(buildAmbientCanvas(drawableScene(1920, 1080), 0, 1080).isNull());
    }

    void canvasHasSurfaceSizeAndOpaqueBackground()
    {
        const QImage img = buildAmbientCanvas(drawableScene(64, 40), 64, 40);
        QVERIFY(!img.isNull());
        QCOMPARE(img.size(), QSize(64, 40));
        QCOMPARE(img.format(), QImage::Format_RGB32);
        QCOMPARE(img.pixel(0, 0), kBackground);
        QCOMPARE(img.pixel(63, 39), kBackground);
    }

    void canvasStrokesOutlineAndLeavesInteriorAlone()
    {
        AmbientScene s = drawableScene(200, 100);
        s.regions.push_back(regionAt(1, 20, 10, 60, 30)); // no label: no text pixels to disturb the check
        const QImage img = buildAmbientCanvas(s, 200, 100);
        QVERIFY(!img.isNull());
        // Top edge at the outline's first row, and the left edge at its first column.
        QCOMPARE(img.pixel(50, 10), kStroke);
        QCOMPARE(img.pixel(20, 25), kStroke);
        // Interior stays background; the stroke does not spill past the box.
        QCOMPARE(img.pixel(50, 25), kBackground);
        QCOMPARE(img.pixel(50, 40), kBackground);
        QCOMPARE(img.pixel(80, 25), kBackground);
    }

    void canvasClipsRegionAtSurfaceEdge()
    {
        AmbientScene s = drawableScene(100, 60);
        s.regions.push_back(regionAt(1, 80, 20, 50, 30)); // runs past the right edge
        const QImage img = buildAmbientCanvas(s, 100, 60);
        QVERIFY(!img.isNull());
        QCOMPARE(img.pixel(90, 20), kStroke); // top edge still visible inside the surface
        QCOMPARE(img.pixel(99, 35), kStroke);   // clipped outline: right stroke sits on the last column
        QCOMPARE(img.pixel(98, 35), kBackground);
    }

    void canvasIsDeterministic()
    {
        AmbientScene s = drawableScene(320, 180);
        s.regions.push_back(regionAt(1, 5, 5, 100, 60, "Alpha"));
        s.regions.push_back(regionAt(2, 150, 90, 120, 70, "Beta"));
        const QImage a = buildAmbientCanvas(s, 320, 180);
        const QImage b = buildAmbientCanvas(s, 320, 180);
        QVERIFY(a == b);
    }

    // Measurement, not a pass/fail gate: prints the median CPU time of one canvas build for a
    // 50-region scene at two monitor sizes. Numbers go to DECISIONS (M05-T03).
    void measureCanvasBuildCpu()
    {
        for (const auto& size : {std::pair<int, int>{1920, 1080}, std::pair<int, int>{3840, 2160}}) {
            AmbientScene s = drawableScene(size.first, size.second);
            for (int i = 0; i < 50; ++i) {
                s.regions.push_back(regionAt(i + 1, (i * 37) % (size.first / 2), (i * 23) % (size.second / 2),
                                              size.first / 4, size.second / 6, "Region " + std::to_string(i)));
            }
            std::vector<qint64> micros;
            for (int run = 0; run < 15; ++run) {
                QElapsedTimer t;
                t.start();
                const QImage img = buildAmbientCanvas(s, size.first, size.second);
                micros.push_back(t.nsecsElapsed() / 1000);
                QVERIFY(!img.isNull());
            }
            std::sort(micros.begin(), micros.end());
            qInfo().noquote() << QStringLiteral("[M05-T03 measure] canvas %1x%2, 50 regions with labels: median %3 us, min %4 us, max %5 us (15 runs)")
                                     .arg(size.first).arg(size.second)
                                     .arg(micros[micros.size() / 2])
                                     .arg(micros.front())
                                     .arg(micros.back());
        }
    }
};

QTEST_MAIN(WorkspaceAmbientOverlayTests)
#include "WorkspaceAmbientOverlayTests.moc"
