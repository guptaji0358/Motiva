#include "workspace/IdentityResolver.h"
#include "workspace/organization/ConflictResolver.h"
#include "workspace/organization/GroupMoveCommand.h"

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
// Rows 4, 6 and 7 are decided outside ConflictResolver (identity, region and group move sources)
// and are tested here against those sources.
// Pure logic: no Win32, no Qt GUI, no shell writes.
// Records batches; every command succeeds. No shell.
class RecordingWriter : public IPositionWriter {
public:
    std::vector<std::vector<ReconcileWrite>> batches;

    std::vector<WriteResult> apply(const std::vector<ReconcileWrite>& batch, const ApplyOptions&) override
    {
        batches.push_back(batch);
        std::vector<WriteResult> out;
        for (const ReconcileWrite& command : batch) {
            WriteResult r;
            r.key = command.key;
            r.outcome = WriteOutcome::Ok;
            out.push_back(r);
        }
        return out;
    }
};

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
    // cell (spiral, 64 steps). Both verified: nothing moves. Neither: the lower item ID keeps it.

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

    void row1_bothVerifiedMovesNothingAndReports()
    {
        SameCellInput in;
        in.first = SameCellClaim{101, true};
        in.second = SameCellClaim{202, true};
        in.layout = layout(WorkspaceBounds{-50, -50, 50, 50});

        const SameCellResult r = ConflictResolver::resolveSameCell(in);
        QCOMPARE(r.resolution, Resolution::Reported);
        QCOMPARE(r.keep, std::uint64_t{0});
        QCOMPARE(r.move, std::uint64_t{0});
    }

    void row1_neitherVerifiedLowerIdKeeps_data()
    {
        QTest::addColumn<int>("firstId");
        QTest::addColumn<int>("secondId");

        QTest::newRow("lower id first") << 101 << 202;
        QTest::newRow("lower id second") << 202 << 101;
    }

    void row1_neitherVerifiedLowerIdKeeps()
    {
        QFETCH(int, firstId);
        QFETCH(int, secondId);

        SameCellInput in;
        in.first = SameCellClaim{static_cast<std::uint64_t>(firstId), false};
        in.second = SameCellClaim{static_cast<std::uint64_t>(secondId), false};
        in.layout = layout(WorkspaceBounds{-50, -50, 50, 50});

        const SameCellResult r = ConflictResolver::resolveSameCell(in);
        QCOMPARE(r.resolution, Resolution::Relocated);
        QCOMPARE(r.keep, std::uint64_t{101});
        QCOMPARE(r.move, std::uint64_t{202});
        QCOMPARE(r.movedTo, (WorkspacePoint{1, 0}));
    }

    void row1_sameItemTwiceIsUndecided()
    {
        // Guard, not a table rule: one item cannot conflict with itself.
        SameCellInput in;
        in.first = SameCellClaim{101, false};
        in.second = SameCellClaim{101, false};
        in.layout = layout(WorkspaceBounds{-50, -50, 50, 50});

        QCOMPARE(ConflictResolver::resolveSameCell(in).resolution, Resolution::Undecided);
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
    // Rule: auto-match only by NTFS file ID equality; otherwise the old item stays missing and is
    // reported. No dialog. Implemented by findRenameCandidate (identity layer).

    void row4_renamedItem_data()
    {
        QTest::addColumn<QString>("oldId");
        QTest::addColumn<QString>("newId");
        QTest::addColumn<bool>("expectMatch");

        QTest::newRow("same file id matches") << "v1:42" << "v1:42" << true;
        QTest::newRow("different file id stays missing") << "v1:42" << "v1:43" << false;
        QTest::newRow("same id on another volume stays missing") << "v1:42" << "v2:42" << false;
        QTest::newRow("old item has no id") << "" << "v1:42" << false;
        QTest::newRow("new item has no id") << "v1:42" << "" << false;
        QTest::newRow("neither has an id, same folder") << "" << "" << false;
    }

    void row4_renamedItem()
    {
        QFETCH(QString, oldId);
        QFETCH(QString, newId);
        QFETCH(bool, expectMatch);

        const ShellItemIdentity last{"C:\\Desk\\old.txt", QString(), ItemType::File, oldId};
        const KnownItemIdentity missing{identityKey(last), last};
        const ShellItemIdentity renamed{"C:\\Desk\\new.txt", QString(), ItemType::File, newId};

        const RenameResult r = findRenameCandidate(missing, {renamed}, QSet<QString>());
        QCOMPARE(r.status, expectMatch ? RenameStatus::Unique : RenameStatus::NoCandidate);
        QCOMPARE(r.candidateIndex, expectMatch ? 0 : -1);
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

    // ---- Row 6: Item on a region boundary ----------------------------------------------
    // Rule: half-open. Left and top edges are inside, right and bottom edges are not.

    void row6_regionBoundary_data()
    {
        QTest::addColumn<int>("x");
        QTest::addColumn<int>("y");
        QTest::addColumn<bool>("expectInside");

        QTest::newRow("interior") << 50 << 40 << true;
        QTest::newRow("left edge") << 10 << 40 << true;
        QTest::newRow("top edge") << 50 << 20 << true;
        QTest::newRow("top-left corner") << 10 << 20 << true;
        QTest::newRow("right edge") << 110 << 40 << false;
        QTest::newRow("bottom edge") << 50 << 80 << false;
        QTest::newRow("bottom-right corner") << 110 << 80 << false;
        QTest::newRow("one unit inside bottom-right") << 109 << 79 << true;
    }

    void row6_regionBoundary()
    {
        QFETCH(int, x);
        QFETCH(int, y);
        QFETCH(bool, expectInside);

        QCOMPARE(SpatialRegionManager::contains(WorkspaceBounds{10, 20, 110, 80}, WorkspacePoint{x, y}),
                 expectInside);
    }

    // ---- Row 7: Group member outside bounds --------------------------------------------
    // Rule: the member fails (not clamped, not sent) and the group is marked partial.

    void row7_groupMemberOutsideBounds()
    {
        SmartGroupManager groups;
        const SmartGroupId group = groups.create("G").id;
        groups.addMember(group, 10, WorkspacePoint{0, 0});
        groups.addMember(group, 11, WorkspacePoint{50, 0});

        WorkspaceConfig config;
        config.scale = 1.0;
        config.bounds = WorkspaceBounds{0, 0, 100, 100};
        const CoordinateEngine engine(config);
        RecordingWriter writer;
        ApplyOptions options;
        options.featureEnabled = true;
        GroupMoveCommand command(engine, writer, options);

        WorkspaceSnapshot snapshot;
        snapshot[10] = KnownItem{"a", WorkspacePoint{1, 1}};
        snapshot[11] = KnownItem{"b", WorkspacePoint{2, 2}};

        const GroupMoveResult r = command.move(groups, group, WorkspacePoint{60, 10}, snapshot);
        QVERIFY(r.partial());
        QCOMPARE(r.members.size(), std::size_t{2});
        QCOMPARE(r.members[0].status, MemberStatus::Placed);
        QCOMPARE(r.members[1].status, MemberStatus::Failed);
        QCOMPARE(r.members[1].reason, MemberReason::OutOfBounds);
        QCOMPARE(writer.batches.size(), std::size_t{1});
        QCOMPARE(writer.batches[0].size(), std::size_t{1});
        QCOMPARE(writer.batches[0][0].key, std::string("a"));
    }

    // ---- Row 8: Placement overlaps a region --------------------------------------------
    // Rule: allowed with a warning; nothing is moved because of it.

    void row8_placementOverlapsRegion()
    {
        SpatialRegionManager regions;
        const auto first = regions.create("A", WorkspaceBounds{0, 0, 100, 100}).id;
        const auto second = regions.create("B", WorkspaceBounds{50, 50, 150, 150}).id;

        const RegionOverlapResult r =
            ConflictResolver::resolveRegionOverlap(WorkspacePoint{60, 60}, regions.list());
        QCOMPARE(r.resolution, Resolution::Warned);
        QCOMPARE(r.position, (WorkspacePoint{60, 60}));
        QCOMPARE(r.regions, (std::vector<std::uint64_t>{first, second}));
    }

    void row8_placementOutsideRegionsIsUnchanged()
    {
        SpatialRegionManager regions;
        regions.create("A", WorkspaceBounds{0, 0, 100, 100});

        // (100, 50) is on the right edge, which is outside (row 6).
        const RegionOverlapResult r =
            ConflictResolver::resolveRegionOverlap(WorkspacePoint{100, 50}, regions.list());
        QCOMPARE(r.resolution, Resolution::Unchanged);
        QCOMPARE(r.position, (WorkspacePoint{100, 50}));
        QVERIFY(r.regions.empty());
    }
};

QTEST_APPLESS_MAIN(WorkspaceConflictTests)
#include "WorkspaceConflictTests.moc"
