#include "workspace/ShellStateReconciler.h"
#include "workspace/WorkspaceModel.h"

#include <QtTest>

#include <initializer_list>
#include <tuple>

using namespace motiva::workspace;

namespace {

WorkspaceConfig config(double scale = 1.0, ShellPoint origin = ShellPoint{0, 0})
{
    WorkspaceConfig c;
    c.origin = origin;
    c.scale = scale;
    c.bounds = WorkspaceBounds{0, 0, 999, 499};
    return c;
}

ShellItemSnapshot shellItem(const char* key, int x, int y, bool known = true)
{
    ShellItemSnapshot s;
    s.key = key;
    s.position = ShellPoint{x, y};
    s.positionKnown = known;
    return s;
}

// Model with one item per (key, workspace x, y).
WorkspaceModel modelWith(const WorkspaceConfig& c, std::initializer_list<std::tuple<const char*, int, int>> items)
{
    WorkspaceModel m(c);
    for (const auto& [key, x, y] : items) {
        ItemId id = 0;
        // Fixture only: every key in these tests is unique and non-duplicate.
        (void)m.addItem(key, WorkspacePoint{x, y}, id);
    }
    return m;
}

} // namespace

class WorkspaceReconcileTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {}
    void placedWithinTolerance();
    void toleranceBoundaryIsInclusive();
    void divergedIsReportedOnlyByDefault();
    void applySavedLayoutPlansWrite();
    void missingItemIsKept();
    void unknownShellItemDefaultOff();
    void placeNewItemsPendsPlacement();
    void shellNotReadyWaits();
    void autoArrangeBlocksAllWrites();
    void unknownPositionIsDiverged();
    void duplicateShellKeyIsConflict();
    void scaleAndOriginConvertBeforeCompare();
    void modelItemWithoutKeyIsSkipped();
    void cleanupTestCase() {}
};

void WorkspaceReconcileTests::placedWithinTolerance()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcilePlan p = reconcile(m, {shellItem("a", 101, 102)}, ReconcileOptions{});
    QCOMPARE(p.placed.size(), std::size_t(1));
    QVERIFY(p.diverged.empty());
    QVERIFY(p.missing.empty());
    QVERIFY(p.toPosition.empty());
}

void WorkspaceReconcileTests::toleranceBoundaryIsInclusive()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}, {"b", 200, 200}});
    ReconcilePlan p = reconcile(m, {shellItem("a", 102, 98), shellItem("b", 203, 200)}, ReconcileOptions{});
    QCOMPARE(p.placed.size(), std::size_t(1));   // 2 px away: placed
    QCOMPARE(p.diverged.size(), std::size_t(1)); // 3 px away: diverged
    QCOMPARE(p.diverged[0].key, std::string("b"));
}

void WorkspaceReconcileTests::divergedIsReportedOnlyByDefault()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcilePlan p = reconcile(m, {shellItem("a", 300, 300)}, ReconcileOptions{});
    QCOMPARE(p.diverged.size(), std::size_t(1));
    QVERIFY(p.toPosition.empty());
}

void WorkspaceReconcileTests::applySavedLayoutPlansWrite()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcileOptions opts;
    opts.applySavedLayout = true;
    ReconcilePlan p = reconcile(m, {shellItem("a", 300, 300)}, opts);
    QCOMPARE(p.toPosition.size(), std::size_t(1));
    QCOMPARE(p.toPosition[0].key, std::string("a"));
    QCOMPARE(p.toPosition[0].target.x, 100);
    QCOMPARE(p.toPosition[0].target.y, 100);
}

void WorkspaceReconcileTests::missingItemIsKept()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcileOptions opts;
    opts.applySavedLayout = true;
    ReconcilePlan p = reconcile(m, {}, opts);
    QCOMPARE(p.missing.size(), std::size_t(1));
    QCOMPARE(p.missing[0].key, std::string("a"));
    QVERIFY(p.toPosition.empty());  // nothing to write for a missing item
    QCOMPARE(m.itemCount(), std::size_t(1));  // model unchanged
}

void WorkspaceReconcileTests::unknownShellItemDefaultOff()
{
    WorkspaceModel m = modelWith(config(), {});
    ReconcilePlan p = reconcile(m, {shellItem("new", 5, 5)}, ReconcileOptions{});
    QCOMPARE(p.addedUnknown.size(), std::size_t(1));
    QVERIFY(p.pendingPlacement.empty());
    QVERIFY(p.toPosition.empty());
}

void WorkspaceReconcileTests::placeNewItemsPendsPlacement()
{
    WorkspaceModel m = modelWith(config(), {});
    ReconcileOptions opts;
    opts.placeNewItems = true;
    ReconcilePlan p = reconcile(m, {shellItem("new", 5, 5)}, opts);
    QCOMPARE(p.pendingPlacement.size(), std::size_t(1));
    QVERIFY(p.toPosition.empty());  // free-slot placement is not implemented; no write
}

void WorkspaceReconcileTests::shellNotReadyWaits()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcileOptions opts;
    opts.shellReady = false;
    opts.applySavedLayout = true;
    ReconcilePlan p = reconcile(m, {shellItem("a", 300, 300)}, opts);
    QVERIFY(p.waiting);
    QVERIFY(p.placed.empty() && p.diverged.empty() && p.missing.empty());
    QVERIFY(p.toPosition.empty());
}

void WorkspaceReconcileTests::autoArrangeBlocksAllWrites()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcileOptions opts;
    opts.autoArrangeOn = true;
    opts.applySavedLayout = true;
    ReconcilePlan p = reconcile(m, {shellItem("a", 300, 300)}, opts);
    QVERIFY(p.preconditionFailed);
    QVERIFY(p.toPosition.empty());
    QVERIFY(p.diverged.empty());  // nothing is evaluated when preconditions fail
}

void WorkspaceReconcileTests::unknownPositionIsDiverged()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcileOptions opts;
    opts.applySavedLayout = true;
    ReconcilePlan p = reconcile(m, {shellItem("a", 0, 0, /*known=*/false)}, opts);
    QCOMPARE(p.diverged.size(), std::size_t(1));
    QVERIFY(!p.diverged[0].observedKnown);
    QCOMPARE(p.toPosition.size(), std::size_t(1));
}

void WorkspaceReconcileTests::duplicateShellKeyIsConflict()
{
    WorkspaceModel m = modelWith(config(), {{"a", 100, 100}});
    ReconcilePlan p = reconcile(m, {shellItem("a", 100, 100), shellItem("a", 400, 400)}, ReconcileOptions{});
    QCOMPARE(p.conflicts.size(), std::size_t(1));
    QVERIFY(p.placed.empty());
    QVERIFY(p.missing.empty());  // present in the shell, so not missing
    QVERIFY(p.diverged.empty()); // ambiguous, so not matched
}

void WorkspaceReconcileTests::scaleAndOriginConvertBeforeCompare()
{
    // workspace (100,100) at scale 1.5 with origin (10,20) -> shell (160,170)
    WorkspaceModel m = modelWith(config(1.5, ShellPoint{10, 20}), {{"a", 100, 100}});
    ReconcilePlan p = reconcile(m, {shellItem("a", 160, 170)}, ReconcileOptions{});
    QCOMPARE(p.placed.size(), std::size_t(1));
    QCOMPARE(p.placed[0].desiredShell.x, 160);
    QCOMPARE(p.placed[0].desiredShell.y, 170);
}

void WorkspaceReconcileTests::modelItemWithoutKeyIsSkipped()
{
    WorkspaceModel m = modelWith(config(), {{"", 100, 100}});
    ReconcilePlan p = reconcile(m, {}, ReconcileOptions{});
    QCOMPARE(p.modelItemsWithoutKey, std::size_t(1));
    QVERIFY(p.missing.empty());
}

QTEST_APPLESS_MAIN(WorkspaceReconcileTests)
#include "WorkspaceReconcileTests.moc"
