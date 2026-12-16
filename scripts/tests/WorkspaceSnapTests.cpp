#include "workspace/organization/SnapEngine.h"

#include <QtTest>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

// Table-driven tests for M04-T01 SnapEngine. Tolerance is inclusive: a difference equal to the
// tolerance snaps, one unit beyond does not.
class WorkspaceSnapTests : public QObject {
    Q_OBJECT

private slots:
    void roundToGrid_data()
    {
        QTest::addColumn<int>("value");
        QTest::addColumn<int>("step");
        QTest::addColumn<int>("expected");

        QTest::newRow("below half rounds down") << 4 << 10 << 0;
        QTest::newRow("half rounds up") << 5 << 10 << 10;
        QTest::newRow("above half rounds up") << 6 << 10 << 10;
        QTest::newRow("on grid unchanged") << 20 << 10 << 20;
        QTest::newRow("negative below half") << -4 << 10 << 0;
        QTest::newRow("negative half rounds toward +inf") << -5 << 10 << 0;
        QTest::newRow("negative past half") << -6 << 10 << -10;
        QTest::newRow("zero") << 0 << 10 << 0;
        QTest::newRow("step one is identity") << 7 << 1 << 7;
        QTest::newRow("step zero disables") << 7 << 0 << 7;
        QTest::newRow("negative step disables") << 7 << -10 << 7;
    }

    void roundToGrid()
    {
        QFETCH(int, value);
        QFETCH(int, step);
        QFETCH(int, expected);
        QCOMPARE(SnapEngine::roundToGrid(value, step), expected);
    }

    void withinTolerance_data()
    {
        QTest::addColumn<int>("candidate");
        QTest::addColumn<int>("target");
        QTest::addColumn<int>("tolerance");
        QTest::addColumn<bool>("expected");

        QTest::newRow("exact tolerance below snaps") << 80 << 90 << 10 << true;
        QTest::newRow("one beyond below does not") << 79 << 90 << 10 << false;
        QTest::newRow("exact tolerance above snaps") << 100 << 90 << 10 << true;
        QTest::newRow("one beyond above does not") << 101 << 90 << 10 << false;
        QTest::newRow("exact match snaps") << 90 << 90 << 10 << true;
        QTest::newRow("zero tolerance exact") << 90 << 90 << 0 << true;
        QTest::newRow("zero tolerance one off") << 91 << 90 << 0 << false;
        QTest::newRow("negative tolerance acts as zero") << 91 << 90 << -5 << false;
        QTest::newRow("negative tolerance exact") << 90 << 90 << -5 << true;
    }

    void withinTolerance()
    {
        QFETCH(int, candidate);
        QFETCH(int, target);
        QFETCH(int, tolerance);
        QFETCH(bool, expected);
        QCOMPARE(SnapEngine::withinTolerance(candidate, target, tolerance), expected);
    }

    // One neighbour at x 200..300 (centre 250). Lines on X: 200, 250, 300.
    void neighbourAlign_data()
    {
        QTest::addColumn<int>("inX");
        QTest::addColumn<int>("inY");
        QTest::addColumn<int>("tolerance");
        QTest::addColumn<int>("expX");
        QTest::addColumn<int>("expY");

        QTest::newRow("low edge exact tol snaps") << 190 << 500 << 10 << 200 << 500;
        QTest::newRow("low edge one beyond stays") << 189 << 500 << 10 << 189 << 500;
        QTest::newRow("high edge exact tol snaps") << 210 << 500 << 10 << 200 << 500;
        QTest::newRow("high edge one beyond stays") << 211 << 500 << 10 << 211 << 500;
        QTest::newRow("centre exact tol snaps") << 240 << 500 << 10 << 250 << 500;
        QTest::newRow("centre one beyond stays") << 239 << 500 << 10 << 239 << 500;
        QTest::newRow("max edge exact tol snaps") << 310 << 500 << 10 << 300 << 500;
        QTest::newRow("max edge one beyond stays") << 311 << 500 << 10 << 311 << 500;
        QTest::newRow("both axes snap") << 245 << 1005 << 10 << 250 << 1005;
        QTest::newRow("y lines use neighbour y range") << 600 << 95 << 5 << 600 << 100;
        QTest::newRow("zero tolerance no snap") << 201 << 500 << 0 << 201 << 500;
        QTest::newRow("zero tolerance exact snap") << 200 << 500 << 0 << 200 << 500;
    }

    void neighbourAlign()
    {
        QFETCH(int, inX);
        QFETCH(int, inY);
        QFETCH(int, tolerance);
        QFETCH(int, expX);
        QFETCH(int, expY);

        // Y range 0..100 for the neighbour in the y-table rows; X range 200..300.
        // A neighbour 200..300 by 0..100 covers both axes used above (y=95 snaps to 100).
        SnapEngine engine(SnapConfig{0, tolerance});
        std::vector<NeighbourRect> neighbours{NeighbourRect{200, 0, 300, 100}};
        const WorkspacePoint out = engine.snapToNeighbours(WorkspacePoint{inX, inY}, neighbours);
        QCOMPARE(out.x, expX);
        QCOMPARE(out.y, expY);
    }

    void nearestLineWinsAcrossNeighbours()
    {
        // Two neighbours on X: low edges at 100 and 108. Candidate 105 with tolerance 10
        // is 5 from 100 and 3 from 108, so it snaps to 108.
        SnapEngine engine(SnapConfig{0, 10});
        std::vector<NeighbourRect> neighbours{
            NeighbourRect{100, 0, 150, 50},
            NeighbourRect{108, 0, 200, 50}};
        const WorkspacePoint out = engine.snapToNeighbours(WorkspacePoint{105, 25}, neighbours);
        QCOMPARE(out.x, 108);
    }

    void gridThenNeighbour()
    {
        // Grid step 10 rounds x=196 to 200, then neighbour edge 200 holds it there.
        // y=503 rounds to 500 with no neighbour in range.
        SnapEngine engine(SnapConfig{10, 3});
        std::vector<NeighbourRect> neighbours{NeighbourRect{200, 0, 300, 100}};
        const WorkspacePoint out = engine.snap(WorkspacePoint{196, 503}, neighbours);
        QCOMPARE(out.x, 200);
        QCOMPARE(out.y, 500);
    }

    void noNeighboursKeepsGridOnly()
    {
        SnapEngine engine(SnapConfig{10, 5});
        const WorkspacePoint out = engine.snap(WorkspacePoint{14, -6}, {});
        QCOMPARE(out.x, 10);
        QCOMPARE(out.y, -10);
    }
};

QTEST_APPLESS_MAIN(WorkspaceSnapTests)
#include "WorkspaceSnapTests.moc"
