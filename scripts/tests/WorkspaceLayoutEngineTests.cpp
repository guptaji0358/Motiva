#include "workspace/organization/IconSpatialLayoutEngine.h"
#include "workspace/organization/SnapEngine.h"

#include <QtTest>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

// Unit tests for M04-T02 IconSpatialLayoutEngine: determinism, the 64-step spiral limit,
// clamping at all four edges, and grid/neighbour snapping through SnapEngine. No Win32.
class WorkspaceLayoutEngineTests : public QObject {
    Q_OBJECT

private:
    static IconLayoutConfig makeConfig(WorkspaceBounds bounds, int gridStep = 0, int tolerance = 0)
    {
        IconLayoutConfig c;
        c.visible = bounds;
        c.snap.gridStep = gridStep;
        c.snap.tolerance = tolerance;
        return c;
    }

    // Occupies every cell (grid units) with |dx| <= radius and |dy| <= radius around the origin.
    static std::vector<WorkspacePoint> squareBlock(int radius, int cell)
    {
        std::vector<WorkspacePoint> out;
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx)
                out.push_back(WorkspacePoint{dx * cell, dy * cell});
        return out;
    }

    static bool sameResult(const PlacementResult& a, const PlacementResult& b)
    {
        return a.position == b.position && a.found == b.found && a.steps == b.steps;
    }

private slots:
    // ---- Determinism -------------------------------------------------------------------

    void determinism_sameInputTwice()
    {
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 500, 500}, 10, 2));
        const std::vector<WorkspacePoint> occupied = {{100, 100}, {110, 100}, {100, 110}, {90, 100}};
        const PlacementResult first = engine.place({101, 99}, occupied);
        const PlacementResult second = engine.place({101, 99}, occupied);
        QVERIFY(sameResult(first, second));
    }

    void determinism_twoEngines()
    {
        const IconSpatialLayoutEngine a(makeConfig({0, 0, 200, 200}, 8, 0));
        const IconSpatialLayoutEngine b(makeConfig({0, 0, 200, 200}, 8, 0));
        const std::vector<WorkspacePoint> occupied = {{64, 64}, {72, 64}, {64, 72}};
        QVERIFY(sameResult(a.place({60, 60}, occupied), b.place({60, 60}, occupied)));
    }

    // ---- Spiral search and the 64-step limit ----------------------------------------

    void spiral_startFreeNoSteps()
    {
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10));
        const PlacementResult r = engine.place({13, 27}, {});
        QVERIFY(r.found);
        QCOMPARE(r.steps, 0);
        QCOMPARE(r.position, (WorkspacePoint{10, 30}));
    }

    void spiral_firstStepIsRight()
    {
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10));
        const PlacementResult r = engine.place({0, 0}, {{0, 0}});
        QVERIFY(r.found);
        QCOMPARE(r.steps, 1);
        QCOMPARE(r.position, (WorkspacePoint{10, 0}));
    }

    void spiral_foundInsideLimit()
    {
        // Radius-3 block occupies spiral steps 0..48. Step 49 is the first cell of the next ring,
        // so the search must succeed at step 49, which is <= 64.
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10));
        const PlacementResult r = engine.place({0, 0}, squareBlock(3, 10));
        QVERIFY(r.found);
        QCOMPARE(r.steps, 49);
        QVERIFY(r.steps <= IconSpatialLayoutEngine::kMaxSpiralSteps);
        // The chosen cell must be outside the block (radius 3).
        QVERIFY(r.position.x > 30 || r.position.x < -30 || r.position.y > 30 || r.position.y < -30);
    }

    void spiral_notFoundWithinLimit()
    {
        // Radius-4 block covers all 65 cells reachable in 0..64 steps (81 cells in total), and the
        // ring-5 cells beyond it are free, but they lie past the limit. Must report not found.
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10));
        const PlacementResult r = engine.place({0, 0}, squareBlock(4, 10));
        QVERIFY(!r.found);
        QCOMPARE(r.steps, IconSpatialLayoutEngine::kMaxSpiralSteps);
        QCOMPARE(r.position, (WorkspacePoint{0, 0}));  // documented fallback: clamped start cell
    }

    void spiral_limitConstantIs64()
    {
        QCOMPARE(IconSpatialLayoutEngine::kMaxSpiralSteps, 64);
    }

    void spiral_notFoundReturnsWithoutLooping()
    {
        // Every cell is occupied in a radius-4 block; the call must still return.
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 100, 100}, 1));
        std::vector<WorkspacePoint> occupied;
        for (int y = 46; y <= 54; ++y)
            for (int x = 46; x <= 54; ++x)
                occupied.push_back(WorkspacePoint{x, y});
        const PlacementResult r = engine.place({50, 50}, occupied);
        QVERIFY(!r.found);
        QCOMPARE(r.steps, 64);
    }

    // ---- Clamping at all four edges ---------------------------------------------------

    void clamp_leftEdge()
    {
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 100, 100}));
        const PlacementResult r = engine.place({-50, 50}, {});
        QVERIFY(r.found);
        QCOMPARE(r.position, (WorkspacePoint{0, 50}));
    }

    void clamp_rightEdge()
    {
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 100, 100}));
        const PlacementResult r = engine.place({150, 50}, {});
        QVERIFY(r.found);
        QCOMPARE(r.position, (WorkspacePoint{100, 50}));
    }

    void clamp_topEdge()
    {
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 100, 100}));
        const PlacementResult r = engine.place({50, -20}, {});
        QVERIFY(r.found);
        QCOMPARE(r.position, (WorkspacePoint{50, 0}));
    }

    void clamp_bottomEdge()
    {
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 100, 100}));
        const PlacementResult r = engine.place({50, 300}, {});
        QVERIFY(r.found);
        QCOMPARE(r.position, (WorkspacePoint{50, 100}));
    }

    void clamp_spiralCandidatesStayInside()
    {
        // Start at the right edge, occupied. Step 1 (101,0) is clamped back to the occupied
        // (100,0). Step 2 (101,1) clamps to (100,1), which is free.
        const IconSpatialLayoutEngine engine(makeConfig({0, 0, 100, 100}));
        const PlacementResult r = engine.place({100, 0}, {{100, 0}});
        QVERIFY(r.found);
        QCOMPARE(r.steps, 2);
        QCOMPARE(r.position, (WorkspacePoint{100, 1}));
        QVERIFY(engine.config().visible.clamp(r.position) == r.position);
    }

    void clamp_invalidBoundsReported()
    {
        const WorkspaceBounds bad{10, 10, 0, 0};
        const IconSpatialLayoutEngine engine(makeConfig(bad));
        const PlacementResult r = engine.place({5, 5}, {});
        QVERIFY(!r.found);
        QCOMPARE(r.position, (WorkspacePoint{5, 5}));
    }

    // ---- Grid and neighbour snapping through SnapEngine ------------------------------

    void snap_gridRoundsStartCell()
    {
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10));
        QCOMPARE(engine.place({13, 27}, {}).position, (WorkspacePoint{10, 30}));
        QCOMPARE(engine.place({15, 25}, {}).position, (WorkspacePoint{20, 30}));
    }

    void snap_neighbourAlignsStartCell()
    {
        // Occupied icon at (52,50) (a 1x1 neighbour). Desired grid cell (50,0) has x 2 away from
        // the neighbour's x line, within tolerance 3, so x snaps to 52. y=0 is 50 away from the
        // neighbour's y line, so y stays 0. The snapped start (52,0) is free.
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10, 3));
        const PlacementResult r = engine.place({50, 0}, {{52, 50}});
        QVERIFY(r.found);
        QCOMPARE(r.steps, 0);
        QCOMPARE(r.position, (WorkspacePoint{52, 0}));
    }

    void snap_matchesSnapEngine()
    {
        const SnapConfig cfg{10, 3};
        const IconSpatialLayoutEngine engine(makeConfig({-1000, -1000, 1000, 1000}, 10, 3));
        const std::vector<WorkspacePoint> occupied = {{52, 50}};
        const WorkspacePoint desired{47, 3};
        const std::vector<NeighbourRect> nb = {NeighbourRect{52, 50, 52, 50}};
        const WorkspacePoint expected = SnapEngine(cfg).snap(desired, nb);
        const PlacementResult r = engine.place(desired, occupied);
        QCOMPARE(r.position, expected);
    }

    void snap_stepZeroUsesUnitCell()
    {
        // With gridStep 0 the spiral cell is 1 unit: step 1 from (0,0) occupied is (1,0).
        const IconSpatialLayoutEngine engine(makeConfig({-100, -100, 100, 100}, 0));
        const PlacementResult r = engine.place({0, 0}, {{0, 0}});
        QVERIFY(r.found);
        QCOMPARE(r.position, (WorkspacePoint{1, 0}));
    }
};

QTEST_APPLESS_MAIN(WorkspaceLayoutEngineTests)
#include "WorkspaceLayoutEngineTests.moc"
