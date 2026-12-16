#include "workspace/viewport/ConnectedLayout.h"
#include "workspace/viewport/ViewportCamera.h"

#include <QtTest>

using namespace motiva::workspace;
using namespace motiva::workspace::viewport;

namespace {

ScreenInfo screen(const std::string& id, int x, int y, int w, int h, bool primary = false)
{
    ScreenInfo s;
    s.id = id;
    s.x = x;
    s.y = y;
    s.width = w;
    s.height = h;
    s.primary = primary;
    return s;
}

// Two 800x600 monitors side by side: A at the left, B at the right. Shared space 1600x600.
std::vector<ScreenInfo> sideBySide()
{
    return {screen("A", 0, 0, 800, 600, true), screen("B", 800, 0, 800, 600)};
}

} // namespace

class WorkspaceConnectedTests : public QObject {
    Q_OBJECT

private slots:
    void sharedRectSpansTwoSideBySideMonitors()
    {
        ConnectedLayout layout(sideBySide());
        QVERIFY(layout.isValid());
        QCOMPARE(layout.sharedWidth(), 1600);
        QCOMPARE(layout.sharedHeight(), 600);

        const WorkspaceBounds b = layout.sharedBounds();
        QCOMPARE(b.minX, 0);
        QCOMPARE(b.minY, 0);
        QCOMPARE(b.maxX, 1599);
        QCOMPARE(b.maxY, 599);
    }

    void originsAreRelativeToTheTopLeftOfTheUnion()
    {
        // Secondary monitor placed to the left of the primary (negative device x).
        ConnectedLayout layout({screen("P", 0, 0, 800, 600, true), screen("S", -800, 0, 800, 600)});
        QCOMPARE(layout.sharedWidth(), 1600);

        const auto s = layout.originOf("S");
        const auto p = layout.originOf("P");
        QVERIFY(s.has_value());
        QVERIFY(p.has_value());
        QCOMPARE(s->x, 0);
        QCOMPARE(p->x, 800);
        QVERIFY(!layout.originOf("missing").has_value());
    }

    void pointOnEachMonitorMapsToItsLocalOffset()
    {
        ConnectedLayout layout(sideBySide());

        const auto a0 = layout.toLocal({0, 0});
        QVERIFY(a0.has_value());
        QCOMPARE(a0->monitorId, std::string("A"));
        QCOMPARE(a0->x, 0);
        QCOMPARE(a0->y, 0);

        const auto a1 = layout.toLocal({799, 599});
        QVERIFY(a1.has_value());
        QCOMPARE(a1->monitorId, std::string("A"));
        QCOMPARE(a1->x, 799);
        QCOMPARE(a1->y, 599);

        const auto b0 = layout.toLocal({800, 0});
        QVERIFY(b0.has_value());
        QCOMPARE(b0->monitorId, std::string("B"));
        QCOMPARE(b0->x, 0);
        QCOMPARE(b0->y, 0);

        const auto b1 = layout.toLocal({1200, 300});
        QVERIFY(b1.has_value());
        QCOMPARE(b1->monitorId, std::string("B"));
        QCOMPARE(b1->x, 400);
        QCOMPARE(b1->y, 300);

        const auto b2 = layout.toLocal({1599, 599});
        QVERIFY(b2.has_value());
        QCOMPARE(b2->monitorId, std::string("B"));
        QCOMPARE(b2->x, 799);
        QCOMPARE(b2->y, 599);
    }

    void pointOnAGapIsRejected()
    {
        // A gap of 200 px between the monitors: shared x 800..999 is empty.
        ConnectedLayout layout({screen("A", 0, 0, 800, 600), screen("B", 1000, 0, 800, 600)});
        QCOMPARE(layout.sharedWidth(), 1800);

        QVERIFY(!layout.toLocal({800, 100}).has_value());
        QVERIFY(!layout.toLocal({900, 100}).has_value());
        QVERIFY(!layout.toLocal({999, 599}).has_value());
        // Edges of the monitors on either side of the gap still map.
        QVERIFY(layout.toLocal({799, 100}).has_value());
        QVERIFY(layout.toLocal({1000, 100}).has_value());
    }

    void pointOutsideAllMonitorsIsRejected()
    {
        ConnectedLayout layout(sideBySide());

        QVERIFY(!layout.toLocal({-1, 0}).has_value());
        QVERIFY(!layout.toLocal({0, -1}).has_value());
        QVERIFY(!layout.toLocal({1600, 0}).has_value());
        QVERIFY(!layout.toLocal({0, 600}).has_value());
        QVERIFY(!layout.toLocal({5000, 5000}).has_value());
    }

    void lShapedLayoutRejectsTheEmptyCorner()
    {
        // A is 800x600 at the origin; B sits below-right, starting at shared x 400.
        // The top-right corner of the union bounding box (x 800..1199, y 0..299) is empty.
        ConnectedLayout layout({screen("A", 0, 0, 800, 600), screen("B", 400, 600, 800, 600)});
        QCOMPARE(layout.sharedWidth(), 1200);
        QCOMPARE(layout.sharedHeight(), 1200);

        QVERIFY(!layout.toLocal({1000, 100}).has_value());
        QVERIFY(layout.toLocal({1000, 900}).has_value());
        const auto b = layout.toLocal({400, 600});
        QVERIFY(b.has_value());
        QCOMPARE(b->monitorId, std::string("B"));
        QCOMPARE(b->x, 0);
        QCOMPARE(b->y, 0);
    }

    void toSharedRejectsOutOfRangeLocalPointsAndUnknownIds()
    {
        ConnectedLayout layout(sideBySide());

        const auto ok = layout.toShared("B", 0, 0);
        QVERIFY(ok.has_value());
        QCOMPARE(ok->x, 800);
        QCOMPARE(ok->y, 0);

        QVERIFY(!layout.toShared("B", -1, 0).has_value());
        QVERIFY(!layout.toShared("B", 800, 0).has_value()); // width is exclusive
        QVERIFY(!layout.toShared("B", 0, 600).has_value());  // height is exclusive
        QVERIFY(!layout.toShared("C", 0, 0).has_value());
    }

    void roundTripLocalToSharedToLocalIsExact()
    {
        // Mixed sizes and a vertical offset, so the offsets are not all the same.
        ConnectedLayout layout({screen("A", 0, 0, 40, 30, true), screen("B", 60, 10, 50, 20)});
        int checked = 0;
        for (const char* id : {"A", "B"}) {
            const auto origin = layout.originOf(id);
            QVERIFY(origin.has_value());
            const int w = std::string(id) == "A" ? 40 : 50;
            const int h = std::string(id) == "A" ? 30 : 20;
            for (int ly = 0; ly < h; ++ly) {
                for (int lx = 0; lx < w; ++lx) {
                    const auto shared = layout.toShared(id, lx, ly);
                    QVERIFY(shared.has_value());
                    const auto back = layout.toLocal(*shared);
                    QVERIFY(back.has_value());
                    QCOMPARE(back->monitorId, std::string(id));
                    QCOMPARE(back->x, lx);
                    QCOMPARE(back->y, ly);
                    ++checked;
                }
            }
        }
        QCOMPARE(checked, 40 * 30 + 50 * 20);
    }

    void roundTripSharedToLocalToSharedIsExactForEveryMappedPoint()
    {
        ConnectedLayout layout({screen("A", 0, 0, 40, 30, true), screen("B", 60, 10, 50, 20)});
        int mapped = 0;
        int rejected = 0;
        for (int y = 0; y < layout.sharedHeight(); ++y) {
            for (int x = 0; x < layout.sharedWidth(); ++x) {
                const auto local = layout.toLocal({x, y});
                if (!local.has_value()) {
                    ++rejected;
                    continue;
                }
                const auto shared = layout.toShared(local->monitorId, local->x, local->y);
                QVERIFY(shared.has_value());
                QCOMPARE(shared->x, x);
                QCOMPARE(shared->y, y);
                ++mapped;
            }
        }
        QCOMPARE(mapped, 40 * 30 + 50 * 20);
        // Shared space is 110 x 30; the rest of it (the gap between A and B) is rejected.
        QCOMPARE(layout.sharedWidth() * layout.sharedHeight(), 110 * 30);
        QCOMPARE(rejected, 110 * 30 - mapped);
    }

    void emptyAndDegenerateInputsAreIgnored()
    {
        ConnectedLayout empty;
        QVERIFY(!empty.isValid());
        QCOMPARE(empty.sharedWidth(), 0);
        QVERIFY(!empty.toLocal({0, 0}).has_value());
        QVERIFY(!empty.sharedBounds().isValid());

        // Zero-size monitor dropped; duplicate ID keeps the first occurrence.
        ConnectedLayout layout({screen("Z", 0, 0, 0, 600), screen("A", 0, 0, 800, 600), screen("A", 900, 0, 100, 100)});
        QVERIFY(layout.isValid());
        QCOMPARE(layout.sharedWidth(), 800);
        QCOMPARE(layout.sharedHeight(), 600);
        QVERIFY(!layout.originOf("Z").has_value());
    }

    void sharedCameraClampsToTheSharedRectangle()
    {
        // ViewportCamera runs over the shared space by taking sharedBounds() as its bounds.
        ConnectedLayout layout(sideBySide());
        CameraConfig cfg;
        cfg.bounds = layout.sharedBounds();
        cfg.minZoom = 0.5;
        cfg.maxZoom = 2.0;
        ViewportCamera cam(cfg);
        QVERIFY(cam.setSurface(800, 600));

        cam.setCenter(5000, 5000);
        const ViewRect r = cam.visibleRect();
        QVERIFY(r.x >= 0.0);
        QVERIFY(r.y >= 0.0);
        QVERIFY(r.x + r.w <= 1600.0 + 1e-9);
        QVERIFY(r.y + r.h <= 600.0 + 1e-9);
    }
};

QTEST_APPLESS_MAIN(WorkspaceConnectedTests)
#include "WorkspaceConnectedTests.moc"
