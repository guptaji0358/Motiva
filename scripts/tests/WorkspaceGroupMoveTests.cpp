#include "workspace/organization/GroupMoveCommand.h"

#include <QtTest>

#include <map>
#include <set>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

// Fake position controller: records every batch and returns configured per-key outcomes.
// Keys in `omit` get no result at all. Unconfigured keys return Ok.
class FakePositionWriter : public IPositionWriter {
public:
    std::vector<std::vector<ReconcileWrite>> batches;
    std::vector<ApplyOptions> options;
    std::map<std::string, WriteOutcome> configured;
    std::set<std::string> omit;

    std::vector<WriteResult> apply(const std::vector<ReconcileWrite>& batch, const ApplyOptions& opts) override
    {
        batches.push_back(batch);
        options.push_back(opts);
        std::vector<WriteResult> out;
        for (const ReconcileWrite& c : batch) {
            if (omit.count(c.key)) continue;
            WriteResult r;
            r.key = c.key;
            r.target = c.target;
            auto it = configured.find(c.key);
            r.outcome = it == configured.end() ? WriteOutcome::Ok : it->second;
            out.push_back(r);
        }
        return out;
    }
};

namespace {

CoordinateEngine makeEngine()
{
    WorkspaceConfig cfg;
    cfg.origin = ShellPoint{0, 0};
    cfg.scale = 1.0;
    cfg.bounds = WorkspaceBounds{0, 0, 1000, 1000};
    return CoordinateEngine(cfg);
}

// Group 1 with members 10 (anchor, offset 0,0), 11 (offset 5,0), 12 (offset 0,7).
SmartGroupManager makeGroup(SmartGroupId& gid)
{
    SmartGroupManager m;
    gid = m.create("G").id;
    m.addMember(gid, 10, WorkspacePoint{0, 0});
    m.addMember(gid, 11, WorkspacePoint{5, 0});
    m.addMember(gid, 12, WorkspacePoint{0, 7});
    return m;
}

WorkspaceSnapshot fullSnapshot()
{
    WorkspaceSnapshot s;
    s[10] = KnownItem{"a", WorkspacePoint{1, 1}};
    s[11] = KnownItem{"b", WorkspacePoint{2, 2}};
    s[12] = KnownItem{"c", WorkspacePoint{3, 3}};
    return s;
}

ApplyOptions liveOptions()
{
    ApplyOptions o;
    o.featureEnabled = true;
    return o;
}

const MemberOutcome* findMember(const GroupMoveResult& r, ItemId item)
{
    for (const MemberOutcome& m : r.members) {
        if (m.item == item) return &m;
    }
    return nullptr;
}

} // namespace

// Unit tests for M04-T05 GroupMoveCommand. Pure logic with a fake controller; no Win32, no shell writes.
// Unit tests only: not part of the main build.
class WorkspaceGroupMoveTests : public QObject {
    Q_OBJECT

private slots:
    void wholeGroupBuildsOneBatch()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());

        QVERIFY(r.ok());
        QCOMPARE(writer.batches.size(), std::size_t{1});
        QCOMPARE(writer.batches[0].size(), std::size_t{3});
        QCOMPARE(writer.batches[0][0].target, (ShellPoint{100, 100}));
        QCOMPARE(writer.batches[0][1].target, (ShellPoint{105, 100}));
        QCOMPARE(writer.batches[0][2].target, (ShellPoint{100, 107}));
        QVERIFY(writer.options[0].featureEnabled);
        QCOMPARE(r.placedCount(), std::size_t{3});
        QVERIFY(!r.partial());
        QCOMPARE(r.record.entries.size(), std::size_t{3});
    }

    void partialWithOneFailingMember()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        writer.configured["b"] = WriteOutcome::ShellCallFailed;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());

        QVERIFY(r.ok());
        QVERIFY(r.partial());
        QCOMPARE(r.members.size(), std::size_t{3});  // no silent loss
        QCOMPARE(r.placedCount(), std::size_t{2});
        QCOMPARE(r.failedCount(), std::size_t{1});
        const MemberOutcome* m = findMember(r, 11);
        QVERIFY(m != nullptr);
        QCOMPARE(m->status, MemberStatus::Failed);
        QCOMPARE(m->reason, MemberReason::WriteFailed);
        QVERIFY(m->writeOutcome == WriteOutcome::ShellCallFailed);
        QVERIFY(m->sent);
    }

    void missingMemberIsReportedNotSent()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());
        WorkspaceSnapshot snap = fullSnapshot();
        snap.erase(12);

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, snap);

        QVERIFY(r.partial());
        QCOMPARE(r.members.size(), std::size_t{3});
        QCOMPARE(r.missingCount(), std::size_t{1});
        QCOMPARE(findMember(r, 12)->status, MemberStatus::Missing);
        QVERIFY(!findMember(r, 12)->sent);
        QCOMPARE(writer.batches[0].size(), std::size_t{2});
    }

    void outOfBoundsMemberFailedNotClamped()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        // Anchor at 998: member 11 lands at x = 1003, past maxX = 1000.
        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{998, 100}, fullSnapshot());

        QVERIFY(r.partial());
        const MemberOutcome* m = findMember(r, 11);
        QCOMPARE(m->status, MemberStatus::Failed);
        QCOMPARE(m->reason, MemberReason::OutOfBounds);
        QVERIFY(!m->sent);
        QCOMPARE(writer.batches[0].size(), std::size_t{2});
    }

    void memberWithoutKeyFailed()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());
        WorkspaceSnapshot snap = fullSnapshot();
        snap[11].key.clear();

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, snap);

        QCOMPARE(findMember(r, 11)->reason, MemberReason::NoKey);
        QCOMPARE(findMember(r, 11)->status, MemberStatus::Failed);
        QCOMPARE(writer.batches[0].size(), std::size_t{2});
    }

    void writerReturningNoResultMarksMemberFailed()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        writer.omit.insert("c");
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());

        QVERIFY(r.partial());
        QCOMPARE(r.members.size(), std::size_t{3});
        QCOMPARE(findMember(r, 12)->status, MemberStatus::Failed);
        QCOMPARE(findMember(r, 12)->reason, MemberReason::NoResult);
    }

    void gridSnappedCountsAsPlaced()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        writer.configured["a"] = WriteOutcome::GridSnapped;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());

        QVERIFY(!r.partial());
        QCOMPARE(findMember(r, 10)->status, MemberStatus::Placed);
    }

    void unknownGroupWritesNothing()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult r = cmd.move(groups, 999, WorkspacePoint{100, 100}, fullSnapshot());

        QCOMPARE(r.error, GroupError::UnknownGroup);
        QCOMPARE(writer.batches.size(), std::size_t{0});
    }

    void allMissingMakesNoWrite()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult r = cmd.move(groups, gid, WorkspacePoint{100, 100}, WorkspaceSnapshot{});

        QCOMPARE(r.missingCount(), std::size_t{3});
        QCOMPARE(writer.batches.size(), std::size_t{0});
        QVERIFY(r.partial());
    }

    void moveDoesNotChangeMembership()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());

        QCOMPARE(groups.get(gid)->anchor, ItemId{10});
        QCOMPARE(groups.get(gid)->members.size(), std::size_t{3});
    }

    void revertRestoresPreMovePositions()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult moved = cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());
        const RevertOutcome back = cmd.revert(moved.record);

        QCOMPARE(writer.batches.size(), std::size_t{2});
        QCOMPARE(writer.batches[1].size(), std::size_t{3});
        QCOMPARE(writer.batches[1][0].target, (ShellPoint{1, 1}));
        QCOMPARE(writer.batches[1][1].target, (ShellPoint{2, 2}));
        QCOMPARE(writer.batches[1][2].target, (ShellPoint{3, 3}));
        QVERIFY(!back.partial());
    }

    void revertSkipsNeverSentMembers()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());
        WorkspaceSnapshot snap = fullSnapshot();
        snap.erase(11);

        const GroupMoveResult moved = cmd.move(groups, gid, WorkspacePoint{100, 100}, snap);
        cmd.revert(moved.record);

        QCOMPARE(moved.record.entries.size(), std::size_t{2});
        QCOMPARE(writer.batches[1].size(), std::size_t{2});
    }

    void revertPartialIsReported()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        CoordinateEngine engine = makeEngine();
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        const GroupMoveResult moved = cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());
        writer.configured["c"] = WriteOutcome::VerifyMismatch;
        const RevertOutcome back = cmd.revert(moved.record);

        QVERIFY(back.partial());
        QCOMPARE(back.members.size(), std::size_t{3});
    }

    void scaledConversionUsesEngine()
    {
        SmartGroupId gid = 0;
        SmartGroupManager groups = makeGroup(gid);
        WorkspaceConfig cfg;
        cfg.origin = ShellPoint{10, 20};
        cfg.scale = 2.0;
        cfg.bounds = WorkspaceBounds{0, 0, 1000, 1000};
        CoordinateEngine engine(cfg);
        FakePositionWriter writer;
        GroupMoveCommand cmd(engine, writer, liveOptions());

        cmd.move(groups, gid, WorkspacePoint{100, 100}, fullSnapshot());

        // shell = origin + workspace * scale
        QCOMPARE(writer.batches[0][0].target, (ShellPoint{210, 220}));
        QCOMPARE(writer.batches[0][1].target, (ShellPoint{220, 220}));
    }

    void errorStrings()
    {
        QCOMPARE(QString::fromLatin1(toString(MemberStatus::Placed)), QStringLiteral("placed"));
        QCOMPARE(QString::fromLatin1(toString(MemberStatus::Failed)), QStringLiteral("failed"));
        QCOMPARE(QString::fromLatin1(toString(MemberStatus::Missing)), QStringLiteral("missing"));
        QCOMPARE(QString::fromLatin1(toString(MemberReason::OutOfBounds)), QStringLiteral("out-of-bounds"));
    }
};

QTEST_APPLESS_MAIN(WorkspaceGroupMoveTests)
#include "WorkspaceGroupMoveTests.moc"
