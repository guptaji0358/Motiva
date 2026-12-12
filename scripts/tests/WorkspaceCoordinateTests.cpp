#include "workspace/CoordinateEngine.h"

#include <QtTest>

#include <cmath>
#include <limits>

using namespace motiva::workspace;

namespace {

void expectShell(ShellPoint p, int x, int y)
{
    QCOMPARE(p.x, x);
    QCOMPARE(p.y, y);
}

void expectWorkspace(WorkspacePoint p, int x, int y)
{
    QCOMPARE(p.x, x);
    QCOMPARE(p.y, y);
}

WorkspaceConfig makeConfig(ShellPoint origin, double scale, WorkspaceBounds bounds)
{
    WorkspaceConfig c;
    c.origin = origin;
    c.scale = scale;
    c.bounds = bounds;
    return c;
}

} // namespace

class WorkspaceCoordinateTests : public QObject {
    Q_OBJECT
private slots:
    // Round trip: workspace -> shell -> workspace is exact on a grid, at 100 % scale.
    void roundTripAtUnitScale()
    {
        const WorkspaceBounds b{0, 0, 1919, 1079};
        CoordinateEngine e(makeConfig({0, 0}, 1.0, b));
        for (int x = 0; x <= 1919; x += 37) {
            for (int y = 0; y <= 1079; y += 53) {
                const WorkspacePoint p{x, y};
                QVERIFY(e.toWorkspace(e.toShell(p)) == p);
            }
        }
    }

    // Round trip at 150 %: every odd coordinate hits a .5 boundary and must still come back exact.
    void roundTripAt150Percent()
    {
        const WorkspaceBounds b{0, 0, 999, 499};
        CoordinateEngine e(makeConfig({0, 0}, 1.5, b));
        for (int x = 0; x <= 999; ++x) {
            const WorkspacePoint p{x, (x * 7) % 500};
            QVERIFY(e.toWorkspace(e.toShell(p)) == p);
        }
    }

    // Negative origin (secondary monitor left of primary) at 100 % and at 150 %.
    void negativeOriginRoundTrip()
    {
        const WorkspaceBounds b{-2000, -1000, 3000, 2000};
        CoordinateEngine unit(makeConfig({-1920, -360}, 1.0, b));
        expectShell(unit.toShell({0, 0}), -1920, -360);
        expectShell(unit.toShell({100, 50}), -1820, -310);
        expectWorkspace(unit.toWorkspace({-1820, -310}), 100, 50);
        expectWorkspace(unit.toWorkspace({-1920, -360}), 0, 0);

        CoordinateEngine scaled(makeConfig({-300, -150}, 1.5, b));
        expectShell(scaled.toShell({0, 0}), -300, -150);
        expectShell(scaled.toShell({10, 20}), -285, -120);
        expectWorkspace(scaled.toWorkspace({-285, -120}), 10, 20);
        expectWorkspace(scaled.toWorkspace({-300, -150}), 0, 0);
    }

    // 150 % scale: a workspace step of 10 is a shell step of 15, and back.
    void scale150Percent()
    {
        const WorkspaceBounds b{0, 0, 999, 499};
        CoordinateEngine e(makeConfig({0, 0}, 1.5, b));
        expectShell(e.toShell({10, 20}), 15, 30);
        expectWorkspace(e.toWorkspace({15, 30}), 10, 20);
        expectShell(e.toShell({3, 3}), 5, 5);          // 4.5 rounds away from zero
        expectWorkspace(e.toWorkspace({5, 5}), 3, 3);  // 3.33 rounds to 3
    }

    // Rounding is round-half-away-from-zero in both directions, symmetric around 0.
    void rounding()
    {
        const WorkspaceBounds b{-500, -500, 500, 500};
        CoordinateEngine e(makeConfig({0, 0}, 1.5, b));
        expectShell(e.toShell({1, 0}), 2, 0);     // 1.5 -> 2
        expectShell(e.toShell({-1, 0}), -2, 0);   // -1.5 -> -2
        expectShell(e.toShell({2, 0}), 3, 0);     // 3.0 exact
        expectWorkspace(e.toWorkspace({1, 0}), 1, 0);    // 0.667 -> 1
        expectWorkspace(e.toWorkspace({-1, 0}), -1, 0);  // -0.667 -> -1
        expectWorkspace(e.toWorkspace({2, 0}), 1, 0);    // 1.333 -> 1
        expectWorkspace(e.toWorkspace({4, 0}), 3, 0);    // 2.667 -> 3
    }

    // Out-of-bounds workspace input is clamped before conversion, not passed through.
    void toShellClampsToBounds()
    {
        const WorkspaceBounds b{0, 0, 999, 499};
        CoordinateEngine e(makeConfig({-100, -50}, 1.5, b));
        expectShell(e.toShell({-5, 2000}), -100, 699);   // clamped to (0, 499): y = -50 + 749
        expectShell(e.toShell({1000, 0}), 1399, -50);    // clamped to (999, 0): x = -100 + 1499
        expectShell(e.toShell({0, 0}), e.toShell({-1, -1}).x, e.toShell({-1, -1}).y);
    }

    // Out-of-range shell input is clamped to the workspace bounds on the way back.
    void toWorkspaceClampsToBounds()
    {
        const WorkspaceBounds b{0, 0, 999, 499};
        CoordinateEngine e(makeConfig({0, 0}, 1.5, b));
        expectWorkspace(e.toWorkspace({100000, -100000}), 999, 0);
        expectWorkspace(e.toWorkspace({-100000, 100000}), 0, 499);
        expectWorkspace(e.toWorkspace({-1, -1}), 0, 0);
    }

    // Bounds are data: the same point clamps differently under different bounds.
    void boundsAreConfigurable()
    {
        const WorkspacePoint p{2000, 0};
        CoordinateEngine small(makeConfig({0, 0}, 1.0, WorkspaceBounds{0, 0, 999, 499}));
        CoordinateEngine large(makeConfig({0, 0}, 1.0, WorkspaceBounds{0, 0, 4999, 499}));
        expectWorkspace(small.clampToBounds(p), 999, 0);
        expectWorkspace(large.clampToBounds(p), 2000, 0);
        expectShell(large.toShell(p), 2000, 0);
        expectShell(small.toShell(p), 999, 0);
    }

    // Extreme scale saturates at the int limits instead of invoking undefined behaviour.
    void hugeScaleSaturates()
    {
        CoordinateEngine e(makeConfig({0, 0}, 1e12, WorkspaceBounds{0, 0, 999, 0}));
        expectShell(e.toShell({1, 0}), std::numeric_limits<int>::max(), 0);
        expectWorkspace(e.toWorkspace({-std::numeric_limits<int>::max(), 0}), 0, 0);
    }

    // Invalid config is sanitised and reported, not left to produce NaN or inverted bounds.
    void invalidConfigIsSanitised()
    {
        CoordinateEngine zero(makeConfig({0, 0}, 0.0, WorkspaceBounds{0, 0, 999, 499}));
        QVERIFY(zero.wasSanitised());
        expectShell(zero.toShell({5, 5}), 5, 5);

        CoordinateEngine nan(makeConfig({0, 0}, std::nan(""), WorkspaceBounds{0, 0, 999, 499}));
        QVERIFY(nan.wasSanitised());
        expectShell(nan.toShell({5, 5}), 5, 5);

        CoordinateEngine inverted(makeConfig({0, 0}, 1.0, WorkspaceBounds{10, 10, 0, 0}));
        QVERIFY(inverted.wasSanitised());
        expectWorkspace(inverted.clampToBounds({50, 50}), 0, 0);

        CoordinateEngine ok(makeConfig({0, 0}, 1.5, WorkspaceBounds{0, 0, 999, 499}));
        QVERIFY(!ok.wasSanitised());
    }
};

QTEST_APPLESS_MAIN(WorkspaceCoordinateTests)
#include "WorkspaceCoordinateTests.moc"
