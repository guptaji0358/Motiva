#include "workspace/organization/SpatialRegionManager.h"

#include <QtTest>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

// Unit tests for M04-T03 SpatialRegionManager. Pure logic, no Win32, no shell writes.
// Overlap is half-open: touching edges do not overlap.
class WorkspaceRegionTests : public QObject {
    Q_OBJECT

private slots:
    void overlap_data()
    {
        QTest::addColumn<int>("ax0");
        QTest::addColumn<int>("ay0");
        QTest::addColumn<int>("ax1");
        QTest::addColumn<int>("ay1");
        QTest::addColumn<int>("bx0");
        QTest::addColumn<int>("by0");
        QTest::addColumn<int>("bx1");
        QTest::addColumn<int>("by1");
        QTest::addColumn<bool>("expected");

        QTest::newRow("interior overlap") << 0 << 0 << 10 << 10 << 5 << 5 << 15 << 15 << true;
        QTest::newRow("contained") << 0 << 0 << 10 << 10 << 2 << 2 << 4 << 4 << true;
        QTest::newRow("identical") << 0 << 0 << 10 << 10 << 0 << 0 << 10 << 10 << true;
        QTest::newRow("touching right edge") << 0 << 0 << 10 << 10 << 10 << 0 << 20 << 10 << false;
        QTest::newRow("touching left edge") << 10 << 0 << 20 << 10 << 0 << 0 << 10 << 10 << false;
        QTest::newRow("touching bottom edge") << 0 << 0 << 10 << 10 << 0 << 10 << 10 << 20 << false;
        QTest::newRow("touching top edge") << 0 << 10 << 10 << 20 << 0 << 0 << 10 << 10 << false;
        QTest::newRow("corner touch only") << 0 << 0 << 10 << 10 << 10 << 10 << 20 << 20 << false;
        QTest::newRow("one unit overlap x") << 0 << 0 << 10 << 10 << 9 << 0 << 20 << 10 << true;
        QTest::newRow("separated") << 0 << 0 << 10 << 10 << 30 << 30 << 40 << 40 << false;
        QTest::newRow("separated on y only") << 0 << 0 << 10 << 10 << 0 << 11 << 10 << 20 << false;
        QTest::newRow("zero-area never overlaps") << 0 << 0 << 0 << 10 << -5 << -5 << 5 << 15 << false;
    }

    void overlap()
    {
        QFETCH(int, ax0);
        QFETCH(int, ay0);
        QFETCH(int, ax1);
        QFETCH(int, ay1);
        QFETCH(int, bx0);
        QFETCH(int, by0);
        QFETCH(int, bx1);
        QFETCH(int, by1);
        QFETCH(bool, expected);

        const WorkspaceBounds a{ax0, ay0, ax1, ay1};
        const WorkspaceBounds b{bx0, by0, bx1, by1};
        QCOMPARE(SpatialRegionManager::overlaps(a, b), expected);
        QCOMPARE(SpatialRegionManager::overlaps(b, a), expected);
    }

    void createAndRead()
    {
        SpatialRegionManager mgr;
        const RegionResult r = mgr.create("Work", WorkspaceBounds{10, 20, 110, 80});

        QVERIFY(r.ok());
        QCOMPARE(r.id, RegionId{1});
        QVERIFY(r.overlaps.empty());
        QCOMPARE(mgr.size(), std::size_t{1});

        const auto got = mgr.get(r.id);
        QVERIFY(got.has_value());
        QCOMPARE(got->id, RegionId{1});
        QCOMPARE(QString::fromStdString(got->label), QStringLiteral("Work"));
        QCOMPARE(got->bounds.minX, 10);
        QCOMPARE(got->bounds.minY, 20);
        QCOMPARE(got->bounds.maxX, 110);
        QCOMPARE(got->bounds.maxY, 80);
    }

    void createAssignsIncreasingIds()
    {
        SpatialRegionManager mgr;
        QCOMPARE(mgr.create("a", WorkspaceBounds{0, 0, 1, 1}).id, RegionId{1});
        QCOMPARE(mgr.create("b", WorkspaceBounds{5, 5, 6, 6}).id, RegionId{2});
        QCOMPARE(mgr.create("c", WorkspaceBounds{9, 9, 10, 10}).id, RegionId{3});
        QCOMPARE(mgr.list().size(), std::size_t{3});
        QCOMPARE(mgr.list().front().id, RegionId{1});
        QCOMPARE(mgr.list().back().id, RegionId{3});
    }

    void createRejectsZeroOrNegativeArea()
    {
        SpatialRegionManager mgr;
        QCOMPARE(mgr.create("flat", WorkspaceBounds{0, 0, 10, 0}).error, RegionError::InvalidRect);
        QCOMPARE(mgr.create("thin", WorkspaceBounds{0, 0, 0, 10}).error, RegionError::InvalidRect);
        QCOMPARE(mgr.create("inverted", WorkspaceBounds{10, 0, 0, 10}).error, RegionError::InvalidRect);
        QCOMPARE(mgr.size(), std::size_t{0});
    }

    void readUnknownIdIsEmpty()
    {
        SpatialRegionManager mgr;
        mgr.create("a", WorkspaceBounds{0, 0, 10, 10});
        QVERIFY(!mgr.get(999).has_value());
        QVERIFY(!mgr.get(0).has_value());
    }

    void overlapWarningOnCreateDoesNotRefuse()
    {
        SpatialRegionManager mgr;
        const RegionId first = mgr.create("first", WorkspaceBounds{0, 0, 100, 100}).id;
        const RegionId second = mgr.create("second", WorkspaceBounds{50, 50, 150, 150}).id;

        // Create succeeded, and the overlap is reported to the caller.
        const RegionResult r = mgr.create("third", WorkspaceBounds{60, 60, 70, 70});
        QVERIFY(r.ok());
        QCOMPARE(r.overlaps.size(), std::size_t{2});
        QCOMPARE(r.overlaps[0], first);
        QCOMPARE(r.overlaps[1], second);
        QCOMPARE(mgr.size(), std::size_t{3});
    }

    void touchingEdgesGiveNoWarning()
    {
        SpatialRegionManager mgr;
        mgr.create("left", WorkspaceBounds{0, 0, 10, 10});
        const RegionResult r = mgr.create("right", WorkspaceBounds{10, 0, 20, 10});
        QVERIFY(r.ok());
        QVERIFY(r.overlaps.empty());
    }

    void moveKeepsSizeAndReportsOverlap()
    {
        SpatialRegionManager mgr;
        const RegionId a = mgr.create("a", WorkspaceBounds{0, 0, 10, 10}).id;
        const RegionId b = mgr.create("b", WorkspaceBounds{100, 100, 130, 120}).id;

        const RegionResult moved = mgr.move(b, WorkspacePoint{5, 5});
        QVERIFY(moved.ok());
        QCOMPARE(moved.id, b);
        QCOMPARE(moved.overlaps.size(), std::size_t{1});
        QCOMPARE(moved.overlaps[0], a);

        const auto got = mgr.get(b);
        QVERIFY(got.has_value());
        QCOMPARE(got->bounds.minX, 5);
        QCOMPARE(got->bounds.minY, 5);
        QCOMPARE(got->bounds.maxX, 35);  // width 30 preserved
        QCOMPARE(got->bounds.maxY, 25);  // height 20 preserved
    }

    void moveDoesNotCountItselfAsOverlap()
    {
        SpatialRegionManager mgr;
        const RegionId a = mgr.create("a", WorkspaceBounds{0, 0, 10, 10}).id;
        const RegionResult moved = mgr.move(a, WorkspacePoint{2, 2});
        QVERIFY(moved.ok());
        QVERIFY(moved.overlaps.empty());
    }

    void resizeKeepsTopLeftAndReportsOverlap()
    {
        SpatialRegionManager mgr;
        const RegionId a = mgr.create("a", WorkspaceBounds{0, 0, 10, 10}).id;
        const RegionId b = mgr.create("b", WorkspaceBounds{20, 0, 30, 10}).id;

        // Growing a to width 25 reaches x in [0, 25), which overlaps b at [20, 30).
        const RegionResult grown = mgr.resize(a, 25, 10);
        QVERIFY(grown.ok());
        QCOMPARE(grown.overlaps.size(), std::size_t{1});
        QCOMPARE(grown.overlaps[0], b);

        const auto got = mgr.get(a);
        QVERIFY(got.has_value());
        QCOMPARE(got->bounds.minX, 0);
        QCOMPARE(got->bounds.minY, 0);
        QCOMPARE(got->bounds.maxX, 25);
        QCOMPARE(got->bounds.maxY, 10);
    }

    void resizeRejectsNonPositiveSize()
    {
        SpatialRegionManager mgr;
        const RegionId a = mgr.create("a", WorkspaceBounds{0, 0, 10, 10}).id;
        QCOMPARE(mgr.resize(a, 0, 10).error, RegionError::InvalidRect);
        QCOMPARE(mgr.resize(a, 10, -1).error, RegionError::InvalidRect);
        const auto got = mgr.get(a);
        QCOMPARE(got->bounds.maxX, 10);  // unchanged
        QCOMPARE(got->bounds.maxY, 10);
    }

    void deleteRemovesRegion()
    {
        SpatialRegionManager mgr;
        const RegionId a = mgr.create("a", WorkspaceBounds{0, 0, 10, 10}).id;
        const RegionId b = mgr.create("b", WorkspaceBounds{20, 20, 30, 30}).id;

        const RegionResult r = mgr.remove(a);
        QVERIFY(r.ok());
        QVERIFY(!mgr.get(a).has_value());
        QVERIFY(mgr.get(b).has_value());
        QCOMPARE(mgr.size(), std::size_t{1});
    }

    void deletedIdIsNotReused()
    {
        SpatialRegionManager mgr;
        const RegionId a = mgr.create("a", WorkspaceBounds{0, 0, 10, 10}).id;
        QVERIFY(mgr.remove(a).ok());
        const RegionId next = mgr.create("b", WorkspaceBounds{0, 0, 10, 10}).id;
        QVERIFY(next != a);
        QVERIFY(!mgr.get(a).has_value());
    }

    void unknownIdOnUpdateAndDelete_data()
    {
        QTest::addColumn<int>("operation");  // 0 move, 1 resize, 2 remove
        QTest::newRow("move") << 0;
        QTest::newRow("resize") << 1;
        QTest::newRow("remove") << 2;
    }

    void unknownIdOnUpdateAndDelete()
    {
        QFETCH(int, operation);
        SpatialRegionManager mgr;
        mgr.create("a", WorkspaceBounds{0, 0, 10, 10});

        RegionResult r;
        if (operation == 0) {
            r = mgr.move(999, WorkspacePoint{1, 1});
        } else if (operation == 1) {
            r = mgr.resize(999, 5, 5);
        } else {
            r = mgr.remove(999);
        }
        QCOMPARE(r.error, RegionError::UnknownId);
        QVERIFY(!r.ok());
        QVERIFY(r.overlaps.empty());
        QCOMPARE(mgr.size(), std::size_t{1});  // nothing changed
        QCOMPARE(mgr.list().front().bounds.maxX, 10);
    }

    void limitAccepts200AndRefuses201()
    {
        SpatialRegionManager mgr;
        // 200 unit cells in a 20 x 10 grid, so no overlaps muddy the limit check.
        for (int i = 0; i < 200; ++i) {
            const int x = (i % 20) * 2;
            const int y = (i / 20) * 2;
            const RegionResult r = mgr.create("cell", WorkspaceBounds{x, y, x + 1, y + 1});
            QVERIFY2(r.ok(), qPrintable(QString("region %1 refused").arg(i + 1)));
        }
        QCOMPARE(mgr.size(), kMaxRegions);
        QCOMPARE(mgr.size(), std::size_t{200});

        const RegionResult refused = mgr.create("overflow", WorkspaceBounds{500, 500, 501, 501});
        QCOMPARE(refused.error, RegionError::LimitReached);
        QVERIFY(!refused.ok());
        QCOMPARE(mgr.size(), std::size_t{200});  // nothing stored
    }

    void limitFreedByDelete()
    {
        SpatialRegionManager mgr;
        RegionId first = 0;
        for (int i = 0; i < 200; ++i) {
            const RegionId id = mgr.create("cell", WorkspaceBounds{i * 2, 0, i * 2 + 1, 1}).id;
            if (i == 0) {
                first = id;
            }
        }
        QCOMPARE(mgr.create("full", WorkspaceBounds{0, 10, 1, 11}).error, RegionError::LimitReached);

        QVERIFY(mgr.remove(first).ok());
        const RegionResult r = mgr.create("fits now", WorkspaceBounds{0, 10, 1, 11});
        QVERIFY(r.ok());
        QCOMPARE(mgr.size(), std::size_t{200});
    }

    void errorStrings()
    {
        QCOMPARE(QString::fromLatin1(toString(RegionError::None)), QStringLiteral("none"));
        QCOMPARE(QString::fromLatin1(toString(RegionError::UnknownId)), QStringLiteral("unknown-id"));
        QCOMPARE(QString::fromLatin1(toString(RegionError::LimitReached)), QStringLiteral("limit-reached"));
        QCOMPARE(QString::fromLatin1(toString(RegionError::InvalidRect)), QStringLiteral("invalid-rect"));
    }
};

QTEST_APPLESS_MAIN(WorkspaceRegionTests)
#include "WorkspaceRegionTests.moc"
