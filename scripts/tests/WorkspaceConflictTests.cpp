#include "workspace/organization/ConflictResolver.h"

#include <QtTest>

#include <cstddef>
#include <vector>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

Q_DECLARE_METATYPE(WorkspacePoint)
Q_DECLARE_METATYPE(std::vector<WorkspacePoint>)
Q_DECLARE_METATYPE(std::vector<std::size_t>)

// Unit tests for M04-T06 ConflictResolver: one test per row of the table in
// new-feature/ORGANIZATION_ENGINE.md section 6 (rows counted from the top, data rows only).
// Rows 1, 2, 3 and 5 are table-driven. Row 4 and the three cases missing from the table are
// skipped with the reason, because the design does not decide them (see the header and the
// open questions O-T06-1 to O-T06-5 in new-feature/milestones/M04_ORGANIZATION_ENGINE.md).
// Pure logic: no Win32, no Qt GUI, no shell writes.
class WorkspaceConflictTests : public QObject {
    Q_OBJECT

private:
    static IconLayoutConfig layout(WorkspaceBounds visible)
    {
        IconLayoutConfig c;
        c.visible = visible;
        c.snap.gridStep = 0;   // no grid rounding: targets are the cells used directly
        c.snap.tolerance = 0;
        return c;
    }

    // Occupies every cell with |dx| <= radius and |dy| <= radius around the origin (cell = 1).
    // Radius 8 covers the whole 64-step spiral, so every candidate is occupied.
    static std::vector<WorkspacePoint> squareBlock(int radius)
    {
        std::vector<WorkspacePoint> out;
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx)
                out.push_back(WorkspacePoint{dx, dy});
        return out;
    }

private slots:
    // ---- Row 1: Two items target the same cell ----------------------------------------
    // Rule: the item already verified at the cell keeps it; the other moves to the nearest free
    // cell (spiral, 64 steps). Implemented only when exactly one claim is verified.

    void row1_sameCell_data()
    {
        QTest::addColumn<bool>("firstVerified");
        QTest::addColumn<bool>("secondVerified");
        QTest::addColumn<std::vector<WorkspacePoint>>("occupied");
        QTest::addColumn<int>("expectKeep");     // 1 = first item, 2 = second item
        QTest::addColumn<int>("expectMoveX");
        QTest::addColumn<int>("expectMoveY");
        QTest::addColumn<int>("expectSteps");

        const std::vector<WorkspacePoint> none;
        // Spiral from (0,0): step 1 = (1,0), step 2 = (1,1), step 3 = (0,1).
        QTest::newRow("first verified, cell otherwise free") << true << false << none << 1 << 1 << 0 << 1;
        QTest::newRow("second verified, cell otherwise free") << false << true << none << 2 << 1 << 0 << 1;
        QTest::newRow("first verified, step 1 occupied") << true << false
            << std::vector<WorkspacePoint>{WorkspacePoint{1, 0}} << 1 << 1 << 1 << 2;
    }

    void row1_sameCell()
    {
        QFETCH(bool, firstVerified);
        QFETCH(bool, secondVerified);
        QFETCH(std::vector<WorkspacePoint>, occupied);
        QFETCH(int, expectKeep);
        QFETCH(int, expectMoveX);
        QFETCH(int, expectMoveY);
        QFETCH(int, expectSteps);

        SameCellInput in;
        in.first = SameCellClaim{101, firstVerified};
        in.second = SameCellClaim{202, secondVerified};
        in.cell = WorkspacePoint{0, 0};
        in.occupied = occupied;
        in.layout = layout(WorkspaceBounds{-50, -50, 50, 50});

        const SameCellResult r = ConflictResolver::resolveSameCell(in);
        QCOMPARE(r.resolution, Resolution::Relocated);
        QCOMPARE(r.keep, expectKeep == 1 ? std::uint64_t{101} : std::uint64_t{202});
        QCOMPARE(r.move, expectKeep == 1 ? std::uint64_t{202} : std::uint64_t{101});
        QCOMPARE(r.movedTo.x, expectMoveX);
        QCOMPARE(r.movedTo.y, expectMoveY);
        QCOMPARE(r.steps, expectSteps);
    }

    void row1_noFreeCellIsUnplaceable()
    {
        SameCellInput in;
        in.first = SameCellClaim{101, true};
        in.second = SameCellClaim{202, false};
        in.cell = WorkspacePoint{0, 0};
        in.occupied = squareBlock(8);
        in.layout = layout(WorkspaceBounds{-50, -50, 50, 50});

        const SameCellResult r = ConflictResolver::resolveSameCell(in);
        QCOMPARE(r.resolution, Resolution::Unplaceable);
        QCOMPARE(r.keep, std::uint64_t{101});
        QCOMPARE(r.move, std::uint64_t{202});
        QCOMPARE(r.movedTo, (WorkspacePoint{0, 0}));
    }

    void row1_bothOrNeitherVerifiedIsUndecided()
    {
        // The table does not say which item wins when both or neither are verified (O-T06-1).
        // Behaviour pinned here: nothing is chosen and nothing is written.
        QSKIP("Row 1 tie (both or neither verified) not decided by the table: open question O-T06-1.");
    }

    // ---- Row 2: Target outside visible desktop ----------------------------------------
    // Rule: clamp to the visible rectangle and record `clamped`. Never write off-screen.

    void row2_outsideVisible_data()
    {
        QTest::addColumn<int>("targetX");
        QTest::addColumn<int>("targetY");
        QTest::addColumn<int>("expectX");
        QTest::addColumn<int>("expectY");
        QTest::addColumn<int>("expectResolution");  // 0 = Unchanged, 1 = Clamped

        QTest::newRow("inside stays")          << 50 << 50 << 50 << 50 << 0;
        QTest::newRow("right edge inclusive")  << 100 << 100 << 100 << 100 << 0;
        QTest::newRow("past right edge")       << 150 << 50 << 100 << 50 << 1;
        QTest::newRow("past top-left corner")  << -5 << -7 << 0 << 0 << 1;
        QTest::newRow("below bottom")          << 40 << 300 << 40 << 100 << 1;
    }

    void row2_outsideVisible()
    {
        QFETCH(int, targetX);
        QFETCH(int, targetY);
        QFETCH(int, expectX);
        QFETCH(int, expectY);
        QFETCH(int, expectResolution);

        const VisibleResult r = ConflictResolver::resolveOutsideVisible(
            WorkspacePoint{targetX, targetY}, WorkspaceBounds{0, 0, 100, 100});
        QCOMPARE(r.position.x, expectX);
        QCOMPARE(r.position.y, expectY);
        QCOMPARE(r.resolution, expectResolution == 0 ? Resolution::Unchanged : Resolution::Clamped);
    }

    void row2_invalidVisibleBoundsIsUndecided()
    {
        // Guard, not a table rule: with no visible rectangle the resolver cannot clamp.
        const VisibleResult r = ConflictResolver::resolveOutsideVisible(
            WorkspacePoint{5, 5}, WorkspaceBounds{10, 10, 0, 0});
        QCOMPARE(r.resolution, Resolution::Undecided);
        QCOMPARE(r.position, (WorkspacePoint{5, 5}));
    }

    // ---- Row 3: Item deleted from shell ------------------------------------------------
    // Rule: keep in the model as `missing`. Never auto-prune.

    void row3_shellDeleted_data()
    {
        QTest::addColumn<bool>("presentInShell");
        QTest::addColumn<int>("expectResolution");  // 0 = Unchanged, 1 = MarkedMissing

        QTest::newRow("present in shell") << true << 0;
        QTest::newRow("deleted from shell kept as missing") << false << 1;
    }

    void row3_shellDeleted()
    {
        QFETCH(bool, presentInShell);
        QFETCH(int, expectResolution);

        const Resolution r = ConflictResolver::resolveShellDeleted(presentInShell);
        QCOMPARE(r, expectResolution == 0 ? Resolution::Unchanged : Resolution::MarkedMissing);
    }

    // ---- Row 4: Item renamed -----------------------------------------------------------
    void row4_renamedItem()
    {
        // Table: "Auto-match only when unambiguous; otherwise ask." DATA_MODEL section Identity
        // gives a candidate rule, but the table's "unambiguous" and the "ask" outcome have no
        // pure representation and the match signal is still open (O-ID-2). Not implemented.
        QSKIP("Row 4 (rename) not implemented: auto-match criteria and the 'ask' outcome are open: O-T06-2.");
    }

    // ---- Row 5: Two shell items with the same key --------------------------------------
    // Rule: log, keep the first, report the rest.

    void row5_duplicateKey_data()
    {
        QTest::addColumn<QStringList>("keys");
        QTest::addColumn<std::vector<std::size_t>>("expectKept");
        QTest::addColumn<std::vector<std::size_t>>("expectReported");

        QTest::newRow("no duplicates")
            << QStringList{"a", "b"} << std::vector<std::size_t>{0, 1} << std::vector<std::size_t>{};
        QTest::newRow("second occurrence reported")
            << QStringList{"a", "b", "a"} << std::vector<std::size_t>{0, 1} << std::vector<std::size_t>{2};
        QTest::newRow("all same, first kept")
            << QStringList{"a", "a", "a"} << std::vector<std::size_t>{0} << std::vector<std::size_t>{1, 2};
        QTest::newRow("empty input")
            << QStringList{} << std::vector<std::size_t>{} << std::vector<std::size_t>{};
    }

    void row5_duplicateKey()
    {
        QFETCH(QStringList, keys);
        QFETCH(std::vector<std::size_t>, expectKept);
        QFETCH(std::vector<std::size_t>, expectReported);

        std::vector<std::string> input;
        for (const QString& k : keys)
            input.push_back(k.toStdString());

        const DuplicateKeyResult r = ConflictResolver::resolveDuplicateKeys(input);
        QCOMPARE(r.kept, expectKept);
        QCOMPARE(r.reported, expectReported);
    }

    // ---- Missing from the table: skipped with the reason -------------------------------

    void missing_itemOnRegionBoundary()
    {
        // No table row covers an item on a region edge. SpatialRegionManager (T03) is half-open,
        // but which side wins for an item is not decided (O-T06-3).
        QSKIP("No table row for an item on a region boundary: open question O-T06-3.");
    }

    void missing_groupMemberOutsideBounds()
    {
        // GroupMoveCommand (T05) already reports an out-of-bounds member as Failed. The table
        // has no row for it, so the conflict rule is not decided here (O-T06-4).
        QSKIP("No table row for a group member outside bounds: open question O-T06-4.");
    }

    void missing_placementOverlapsRegion()
    {
        // ORGANIZATION section 3 says overlap is allowed and warned. Section 6 has no row, so
        // there is no conflict outcome to return (O-T06-5).
        QSKIP("No table row for a placement overlapping a region: open question O-T06-5.");
    }
};

QTEST_APPLESS_MAIN(WorkspaceConflictTests)
#include "WorkspaceConflictTests.moc"
