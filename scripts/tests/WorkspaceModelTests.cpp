#include "workspace/WorkspaceModel.h"
#include "workspace/WorkspaceStateManager.h"

#include <QtTest>

#include <vector>

using namespace motiva::workspace;

namespace {

WorkspaceConfig boundedConfig()
{
    WorkspaceConfig c;
    c.origin = ShellPoint{0, 0};
    c.scale = 1.0;
    c.bounds = WorkspaceBounds{0, 0, 999, 499};
    return c;
}

} // namespace

class WorkspaceModelTests : public QObject {
    Q_OBJECT
private slots:
    void addItemStoresPosition();
    void addItemClampsToBounds();
    void moveItemClampsToBounds();
    void moveItemUnknownIdFails();
    void removeItemUnknownIdFails();
    void removeItemThenIdNotReused();
    void duplicateNonEmptyKeyRejected();
    void emptyKeysAreNotUnique();
    void regionClampedToBounds();
    void regionInvalidRectangleRejected();
    void removeRegionUnknownFails();
    void sanitisedConfigStillClamps();
    void managerEmitsAddMoveRemove();
    void managerEmitsRegionChanges();
    void managerEmitsNothingOnFailure();
    void managerUnsubscribeStopsCallbacks();
    void managerMoveReportsPreviousPosition();
};

void WorkspaceModelTests::addItemStoresPosition()
{
    WorkspaceModel m(boundedConfig());
    ItemId id = 0;
    QCOMPARE(m.addItem("a", WorkspacePoint{10, 20}, id), ModelError::None);
    QVERIFY(id != 0);
    const WorkspaceItem* it = m.item(id);
    QVERIFY(it);
    QCOMPARE(it->position, (WorkspacePoint{10, 20}));
    QCOMPARE(it->key, std::string("a"));
    QCOMPARE(m.itemCount(), std::size_t(1));
}

void WorkspaceModelTests::addItemClampsToBounds()
{
    WorkspaceModel m(boundedConfig());
    ItemId a = 0, b = 0;
    QCOMPARE(m.addItem("", WorkspacePoint{-50, -1}, a), ModelError::None);
    QCOMPARE(m.addItem("", WorkspacePoint{5000, 9000}, b), ModelError::None);
    QCOMPARE(m.item(a)->position, (WorkspacePoint{0, 0}));
    QCOMPARE(m.item(b)->position, (WorkspacePoint{999, 499}));
}

void WorkspaceModelTests::moveItemClampsToBounds()
{
    WorkspaceModel m(boundedConfig());
    ItemId id = 0;
    QCOMPARE(m.addItem("", WorkspacePoint{1, 1}, id), ModelError::None);
    WorkspacePoint out{};
    QCOMPARE(m.moveItem(id, WorkspacePoint{-7, 800}, &out), ModelError::None);
    QCOMPARE(out, (WorkspacePoint{0, 499}));
    QCOMPARE(m.item(id)->position, (WorkspacePoint{0, 499}));
}

void WorkspaceModelTests::moveItemUnknownIdFails()
{
    WorkspaceModel m(boundedConfig());
    QCOMPARE(m.moveItem(42, WorkspacePoint{1, 1}), ModelError::UnknownItem);
}

void WorkspaceModelTests::removeItemUnknownIdFails()
{
    WorkspaceModel m(boundedConfig());
    QCOMPARE(m.removeItem(42), ModelError::UnknownItem);
}

void WorkspaceModelTests::removeItemThenIdNotReused()
{
    WorkspaceModel m(boundedConfig());
    ItemId a = 0, b = 0, c = 0;
    QCOMPARE(m.addItem("", WorkspacePoint{1, 1}, a), ModelError::None);
    QCOMPARE(m.addItem("", WorkspacePoint{2, 2}, b), ModelError::None);
    QCOMPARE(m.removeItem(a), ModelError::None);
    QVERIFY(!m.hasItem(a));
    QCOMPARE(m.addItem("", WorkspacePoint{3, 3}, c), ModelError::None);
    QVERIFY(c != a);
    QVERIFY(c != b);
    QCOMPARE(m.itemCount(), std::size_t(2));
}

void WorkspaceModelTests::duplicateNonEmptyKeyRejected()
{
    WorkspaceModel m(boundedConfig());
    ItemId a = 0, b = 0;
    QCOMPARE(m.addItem("shortcut:notepad", WorkspacePoint{1, 1}, a), ModelError::None);
    QCOMPARE(m.addItem("shortcut:notepad", WorkspacePoint{2, 2}, b), ModelError::DuplicateItemKey);
    QCOMPARE(m.itemCount(), std::size_t(1));
    // After removal the key is free again.
    QCOMPARE(m.removeItem(a), ModelError::None);
    QCOMPARE(m.addItem("shortcut:notepad", WorkspacePoint{2, 2}, b), ModelError::None);
}

void WorkspaceModelTests::emptyKeysAreNotUnique()
{
    WorkspaceModel m(boundedConfig());
    ItemId a = 0, b = 0;
    QCOMPARE(m.addItem("", WorkspacePoint{1, 1}, a), ModelError::None);
    QCOMPARE(m.addItem("", WorkspacePoint{1, 1}, b), ModelError::None);
    QCOMPARE(m.itemCount(), std::size_t(2));
}

void WorkspaceModelTests::regionClampedToBounds()
{
    WorkspaceModel m(boundedConfig());
    RegionId id = 0;
    QCOMPARE(m.addRegion("left", WorkspaceBounds{-100, -100, 50, 50}, id), ModelError::None);
    const WorkspaceRegion* r = m.region(id);
    QVERIFY(r);
    QCOMPARE(r->area.minX, 0);
    QCOMPARE(r->area.minY, 0);
    QCOMPARE(r->area.maxX, 50);
    QCOMPARE(r->area.maxY, 50);
    QCOMPARE(r->name, std::string("left"));
}

void WorkspaceModelTests::regionInvalidRectangleRejected()
{
    WorkspaceModel m(boundedConfig());
    RegionId id = 0;
    QCOMPARE(m.addRegion("bad", WorkspaceBounds{10, 10, 5, 20}, id), ModelError::InvalidRegion);
    QCOMPARE(m.regionCount(), std::size_t(0));
}

void WorkspaceModelTests::removeRegionUnknownFails()
{
    WorkspaceModel m(boundedConfig());
    QCOMPARE(m.removeRegion(7), ModelError::UnknownRegion);
}

void WorkspaceModelTests::sanitisedConfigStillClamps()
{
    WorkspaceConfig bad = boundedConfig();
    bad.scale = -3.0;
    bad.bounds = WorkspaceBounds{10, 10, 0, 0}; // invalid: sanitised to the single point (0,0)
    WorkspaceModel m(bad);
    QVERIFY(m.wasConfigSanitised());
    ItemId id = 0;
    QCOMPARE(m.addItem("", WorkspacePoint{500, 500}, id), ModelError::None);
    QCOMPARE(m.item(id)->position, (WorkspacePoint{0, 0}));
}

void WorkspaceModelTests::managerEmitsAddMoveRemove()
{
    WorkspaceStateManager mgr(boundedConfig());
    std::vector<WorkspaceChange> seen;
    mgr.subscribe([&seen](const WorkspaceChange& c) { seen.push_back(c); });

    ItemId id = 0;
    QCOMPARE(mgr.addItem("k", WorkspacePoint{5, 5}, id), ModelError::None);
    QCOMPARE(mgr.moveItem(id, WorkspacePoint{9000, 1}), ModelError::None);
    QCOMPARE(mgr.removeItem(id), ModelError::None);

    QCOMPARE(seen.size(), std::size_t(3));
    QCOMPARE(seen[0].kind, ChangeKind::ItemAdded);
    QCOMPARE(seen[0].itemId, id);
    QCOMPARE(seen[0].to, (WorkspacePoint{5, 5}));
    QCOMPARE(seen[1].kind, ChangeKind::ItemMoved);
    QCOMPARE(seen[1].to, (WorkspacePoint{999, 1}));
    QCOMPARE(seen[2].kind, ChangeKind::ItemRemoved);
    QCOMPARE(seen[2].itemId, id);
}

void WorkspaceModelTests::managerEmitsRegionChanges()
{
    WorkspaceStateManager mgr(boundedConfig());
    std::vector<WorkspaceChange> seen;
    mgr.subscribe([&seen](const WorkspaceChange& c) { seen.push_back(c); });

    RegionId r = 0;
    QCOMPARE(mgr.addRegion("zone", WorkspaceBounds{0, 0, 10, 10}, r), ModelError::None);
    QCOMPARE(mgr.removeRegion(r), ModelError::None);

    QCOMPARE(seen.size(), std::size_t(2));
    QCOMPARE(seen[0].kind, ChangeKind::RegionAdded);
    QCOMPARE(seen[0].regionId, r);
    QCOMPARE(seen[1].kind, ChangeKind::RegionRemoved);
}

void WorkspaceModelTests::managerEmitsNothingOnFailure()
{
    WorkspaceStateManager mgr(boundedConfig());
    int calls = 0;
    mgr.subscribe([&calls](const WorkspaceChange&) { ++calls; });

    ItemId a = 0;
    QCOMPARE(mgr.addItem("dup", WorkspacePoint{1, 1}, a), ModelError::None);
    ItemId b = 0;
    QCOMPARE(mgr.addItem("dup", WorkspacePoint{2, 2}, b), ModelError::DuplicateItemKey);
    QCOMPARE(mgr.removeItem(999), ModelError::UnknownItem);
    QCOMPARE(mgr.moveItem(999, WorkspacePoint{1, 1}), ModelError::UnknownItem);
    RegionId r = 0;
    QCOMPARE(mgr.addRegion("bad", WorkspaceBounds{5, 5, 1, 1}, r), ModelError::InvalidRegion);
    QCOMPARE(mgr.removeRegion(999), ModelError::UnknownRegion);

    QCOMPARE(calls, 1); // only the first successful add
}

void WorkspaceModelTests::managerUnsubscribeStopsCallbacks()
{
    WorkspaceStateManager mgr(boundedConfig());
    int calls = 0;
    const auto token = mgr.subscribe([&calls](const WorkspaceChange&) { ++calls; });

    ItemId id = 0;
    QCOMPARE(mgr.addItem("", WorkspacePoint{1, 1}, id), ModelError::None);
    mgr.unsubscribe(token);
    QCOMPARE(mgr.moveItem(id, WorkspacePoint{2, 2}), ModelError::None);

    QCOMPARE(calls, 1);
}

void WorkspaceModelTests::managerMoveReportsPreviousPosition()
{
    WorkspaceStateManager mgr(boundedConfig());
    ItemId id = 0;
    QCOMPARE(mgr.addItem("", WorkspacePoint{100, 100}, id), ModelError::None);

    WorkspaceChange captured{};
    mgr.subscribe([&captured](const WorkspaceChange& c) { captured = c; });
    QCOMPARE(mgr.moveItem(id, WorkspacePoint{-1, 300}), ModelError::None);

    QCOMPARE(captured.kind, ChangeKind::ItemMoved);
    QCOMPARE(captured.from, (WorkspacePoint{100, 100}));
    QCOMPARE(captured.to, (WorkspacePoint{0, 300}));
}

QTEST_APPLESS_MAIN(WorkspaceModelTests)
#include "WorkspaceModelTests.moc"
