#include "workspace/organization/SmartGroupManager.h"

#include <QtTest>

using namespace motiva::workspace;
using namespace motiva::workspace::organization;

// Unit tests for M04-T04 SmartGroupManager. Pure logic, no Win32, no shell writes.
// Unit tests only: not part of the main build.
class WorkspaceGroupTests : public QObject {
    Q_OBJECT

private slots:
    void oneGroupPerItem()
    {
        SmartGroupManager mgr;
        const SmartGroupId a = mgr.create("A").id;
        const SmartGroupId b = mgr.create("B").id;

        QVERIFY(mgr.addMember(a, 10, WorkspacePoint{0, 0}).ok());
        QCOMPARE(mgr.addMember(b, 10, WorkspacePoint{1, 1}).error, GroupError::ItemAlreadyGrouped);
        QCOMPARE(mgr.addMember(a, 10, WorkspacePoint{2, 2}).error, GroupError::ItemAlreadyGrouped);

        // Refused add changes nothing.
        QCOMPARE(mgr.groupOf(10).value(), a);
        QCOMPARE(mgr.get(a)->members.size(), std::size_t{1});
        QCOMPARE(mgr.get(b)->members.size(), std::size_t{0});
    }

    void groupOfUnknownItemIsEmpty()
    {
        SmartGroupManager mgr;
        QVERIFY(!mgr.groupOf(99).has_value());
    }

    void zeroItemIdRefused()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        QCOMPARE(mgr.addMember(g, 0, WorkspacePoint{0, 0}).error, GroupError::InvalidItem);
        QVERIFY(!mgr.groupOf(0).has_value());
    }

    void firstMemberBecomesAnchorWithZeroOffset()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        QVERIFY(mgr.addMember(g, 5, WorkspacePoint{7, 7}).ok());  // offset ignored for first member
        QVERIFY(mgr.addMember(g, 6, WorkspacePoint{3, -2}).ok());

        const SmartGroup grp = mgr.get(g).value();
        QCOMPARE(grp.anchor, ItemId{5});
        QCOMPARE(grp.members[0].offset, (WorkspacePoint{0, 0}));
        QCOMPARE(grp.members[1].offset, (WorkspacePoint{3, -2}));
    }

    void anchorAndOffsetsResolve()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{4, 0});
        mgr.addMember(g, 3, WorkspacePoint{0, -3});

        const GroupResolution res = mgr.resolve(g, WorkspacePoint{100, 50}, nullptr);
        QVERIFY(res.ok());
        QVERIFY(!res.partial());
        QCOMPARE(res.members.size(), std::size_t{3});
        QCOMPARE(res.members[0].position, (WorkspacePoint{100, 50}));
        QCOMPARE(res.members[1].position, (WorkspacePoint{104, 50}));
        QCOMPARE(res.members[2].position, (WorkspacePoint{100, 47}));
        QVERIFY(res.members[0].present && res.members[1].present && res.members[2].present);
    }

    void partialStateListsMissingNeverDrops()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{4, 0});
        mgr.addMember(g, 3, WorkspacePoint{8, 0});

        // Item 2 was removed from the shell.
        const KnownItemPredicate known = [](ItemId id) { return id != 2; };
        const GroupResolution res = mgr.resolve(g, WorkspacePoint{0, 0}, known);

        QVERIFY(res.ok());
        QVERIFY(res.partial());
        QCOMPARE(res.members.size(), std::size_t{3});  // nothing dropped
        QCOMPARE(res.missing.size(), std::size_t{1});
        QCOMPARE(res.missing[0], ItemId{2});
        QVERIFY(res.members[0].present);
        QVERIFY(!res.members[1].present);
        QCOMPARE(res.members[1].item, ItemId{2});
        QCOMPARE(res.members[1].position, (WorkspacePoint{4, 0}));  // still computed
        QVERIFY(res.members[2].present);
    }

    void missingAnchorIsReported()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{4, 0});

        const KnownItemPredicate known = [](ItemId id) { return id != 1; };
        const GroupResolution res = mgr.resolve(g, WorkspacePoint{0, 0}, known);
        QCOMPARE(res.missing.size(), std::size_t{1});
        QCOMPARE(res.missing[0], ItemId{1});
        QCOMPARE(res.members.size(), std::size_t{2});
    }

    void allMissingIsStillPartialNotDropped()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{1, 0});

        const KnownItemPredicate none = [](ItemId) { return false; };
        const GroupResolution res = mgr.resolve(g, WorkspacePoint{0, 0}, none);
        QCOMPARE(res.members.size(), std::size_t{2});
        QCOMPARE(res.missing.size(), std::size_t{2});
    }

    void deleteGroupReleasesMembers()
    {
        SmartGroupManager mgr;
        const SmartGroupId a = mgr.create("A").id;
        mgr.addMember(a, 1, WorkspacePoint{0, 0});
        mgr.addMember(a, 2, WorkspacePoint{1, 0});

        QVERIFY(mgr.deleteGroup(a).ok());
        QVERIFY(!mgr.get(a).has_value());
        QVERIFY(!mgr.groupOf(1).has_value());
        QVERIFY(!mgr.groupOf(2).has_value());
        QCOMPARE(mgr.size(), std::size_t{0});

        // Released items can join another group.
        const SmartGroupId b = mgr.create("B").id;
        QVERIFY(mgr.addMember(b, 1, WorkspacePoint{0, 0}).ok());
        QCOMPARE(mgr.groupOf(1).value(), b);
    }

    void removeMemberReleasesItem()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{3, 0});

        QVERIFY(mgr.removeMember(g, 2).ok());
        QVERIFY(!mgr.groupOf(2).has_value());
        QCOMPARE(mgr.get(g)->members.size(), std::size_t{1});
        QCOMPARE(mgr.removeMember(g, 2).error, GroupError::UnknownMember);
    }

    void removingAnchorPromotesFirstRemaining()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{4, 2});
        mgr.addMember(g, 3, WorkspacePoint{6, 0});

        QVERIFY(mgr.removeMember(g, 1).ok());
        const SmartGroup grp = mgr.get(g).value();
        QCOMPARE(grp.anchor, ItemId{2});
        QCOMPARE(grp.members[0].item, ItemId{2});
        QCOMPARE(grp.members[0].offset, (WorkspacePoint{0, 0}));
        QCOMPARE(grp.members[1].offset, (WorkspacePoint{2, -2}));
    }

    void removingLastMemberLeavesEmptyGroup()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        QVERIFY(mgr.removeMember(g, 1).ok());
        QCOMPARE(mgr.get(g)->anchor, ItemId{0});
        QVERIFY(mgr.get(g)->members.empty());
    }

    void setAnchorRebasesOffsets()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        mgr.addMember(g, 2, WorkspacePoint{5, 1});

        QVERIFY(mgr.setAnchor(g, 2).ok());
        const SmartGroup grp = mgr.get(g).value();
        QCOMPARE(grp.anchor, ItemId{2});
        QCOMPARE(grp.members[0].offset, (WorkspacePoint{-5, -1}));
        QCOMPARE(grp.members[1].offset, (WorkspacePoint{0, 0}));

        // Each member keeps its absolute position relative to the old anchor.
        const GroupResolution res = mgr.resolve(g, WorkspacePoint{0, 0}, nullptr);
        QCOMPARE(res.members[0].position, (WorkspacePoint{-5, -1}));
        QCOMPARE(res.members[1].position, (WorkspacePoint{0, 0}));
    }

    void setAnchorRefusesNonMember()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("G").id;
        mgr.addMember(g, 1, WorkspacePoint{0, 0});
        QCOMPARE(mgr.setAnchor(g, 9).error, GroupError::UnknownMember);
        QCOMPARE(mgr.get(g)->anchor, ItemId{1});
    }

    void renameGroup()
    {
        SmartGroupManager mgr;
        const SmartGroupId g = mgr.create("old").id;
        QVERIFY(mgr.rename(g, "new").ok());
        QCOMPARE(QString::fromStdString(mgr.get(g)->name), QStringLiteral("new"));
    }

    void unknownGroupErrors()
    {
        SmartGroupManager mgr;
        const SmartGroupId ghost = 42;
        QCOMPARE(mgr.rename(ghost, "x").error, GroupError::UnknownGroup);
        QCOMPARE(mgr.deleteGroup(ghost).error, GroupError::UnknownGroup);
        QCOMPARE(mgr.addMember(ghost, 1, WorkspacePoint{0, 0}).error, GroupError::UnknownGroup);
        QCOMPARE(mgr.removeMember(ghost, 1).error, GroupError::UnknownGroup);
        QCOMPARE(mgr.setAnchor(ghost, 1).error, GroupError::UnknownGroup);
        QVERIFY(!mgr.get(ghost).has_value());
        QCOMPARE(mgr.resolve(ghost, WorkspacePoint{0, 0}, nullptr).error, GroupError::UnknownGroup);
        QCOMPARE(mgr.size(), std::size_t{0});
    }

    void groupIdsNeverReused()
    {
        SmartGroupManager mgr;
        const SmartGroupId first = mgr.create("a").id;
        QVERIFY(mgr.deleteGroup(first).ok());
        const SmartGroupId second = mgr.create("b").id;
        QVERIFY(second > first);
        QVERIFY(!mgr.get(first).has_value());
    }

    void errorStrings()
    {
        QCOMPARE(QString::fromLatin1(toString(GroupError::None)), QStringLiteral("none"));
        QCOMPARE(QString::fromLatin1(toString(GroupError::UnknownGroup)), QStringLiteral("unknown-group"));
        QCOMPARE(QString::fromLatin1(toString(GroupError::UnknownMember)), QStringLiteral("unknown-member"));
        QCOMPARE(QString::fromLatin1(toString(GroupError::ItemAlreadyGrouped)),
                 QStringLiteral("item-already-grouped"));
        QCOMPARE(QString::fromLatin1(toString(GroupError::InvalidItem)), QStringLiteral("invalid-item"));
    }
};

QTEST_APPLESS_MAIN(WorkspaceGroupTests)
#include "WorkspaceGroupTests.moc"
