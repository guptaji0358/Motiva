#include "workspace/ExplorerLifecycleMonitor.h"
#include "workspace/NativeIconPositionController.h"
#include "workspace/ShellPort.h"

#include <QtTest>

#include <map>
#include <string>
#include <vector>

using namespace motiva::workspace;

namespace {

// Fake port: no Win32. Records every call so tests can assert "no shell call was made".
class FakePort final : public IShellPort {
public:
    int writeCalls = 0;
    int readCalls = 0;
    bool autoArrange = false;
    bool alignToGrid = false;
    DesktopMetrics metrics{ShellPoint{0, 0}, 1920, 1080};
    std::map<std::string, ShellPoint> positions;
    std::map<std::string, bool> hidden;            // keys whose read-back is unknown
    ShellStatus writeStatus = ShellStatus::Ok;     // status returned by every write
    int writeFailuresLeft = -1;                    // if >=0, only that many writes fail
    bool snapToGrid8 = false;                      // simulate grid snapping on write

    ShellCallResult snapshot(std::vector<ShellItemSnapshot>&) override { return {}; }

    ShellCallResult readPosition(const std::string& key, ShellPoint& out, bool& known) override
    {
        ++readCalls;
        auto it = positions.find(key);
        known = it != positions.end() && !hidden[key];
        if (known) out = it->second;
        return {};
    }

    ShellCallResult writePosition(const std::string& key, ShellPoint target) override
    {
        ++writeCalls;
        if (writeFailuresLeft > 0) {
            --writeFailuresLeft;
            return {writeStatus, static_cast<std::int32_t>(0x80070005)};
        }
        if (writeFailuresLeft < 0 && writeStatus != ShellStatus::Ok) {
            return {writeStatus, 0};
        }
        if (snapToGrid8) {
            target.x = (target.x + 4) / 8 * 8;
            target.y = (target.y + 4) / 8 * 8;
        }
        positions[key] = target;
        return {};
    }

    bool autoArrangeEnabled() override { return autoArrange; }
    bool alignToGridEnabled() override { return alignToGrid; }
    DesktopMetrics desktopMetrics() override { return metrics; }
};

ApplyOptions enabled()
{
    ApplyOptions o;
    o.featureEnabled = true;
    return o;
}

std::vector<ReconcileWrite> batch(std::initializer_list<std::pair<const char*, ShellPoint>> items)
{
    std::vector<ReconcileWrite> out;
    for (const auto& [key, p] : items) {
        out.push_back(ReconcileWrite{key, p});
    }
    return out;
}

} // namespace

class WorkspaceShellAdapterTests : public QObject {
    Q_OBJECT
private slots:
    void featureOffMakesNoShellCall();
    void autoArrangeBlocksWithoutShellCall();
    void writesOutsideVisibleAreaAreRefused();
    void writeIsVerifiedOk();
    void gridSnapIsReportedNotFailed();
    void mismatchWithoutGridIsVerifyMismatch();
    void unknownReadBackIsVerifyMismatch();
    void accessDeniedCountsAsFailure();
    void threeFailuresAbortRestOfBatch();
    void notReadyAbortsBatch();
    void everyCommandGetsOneResult();

    void monitorStartsWaiting();
    void viewReadyRequestsOneReconcile();
    void waitingPastBudgetFails();
    void taskbarCreatedRestartsBudget();
    void shellFailureFromReadyDropsToWaiting();
};

void WorkspaceShellAdapterTests::featureOffMakesNoShellCall()
{
    FakePort port;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{10, 10}}}), ApplyOptions{});
    QCOMPARE(r.size(), std::size_t(1));
    QCOMPARE(r[0].outcome, WriteOutcome::FeatureDisabled);
    QCOMPARE(port.writeCalls, 0);
    QCOMPARE(port.readCalls, 0);
}

void WorkspaceShellAdapterTests::autoArrangeBlocksWithoutShellCall()
{
    FakePort port;
    port.autoArrange = true;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{10, 10}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::PreconditionFailed);
    QCOMPARE(port.writeCalls, 0);
}

void WorkspaceShellAdapterTests::writesOutsideVisibleAreaAreRefused()
{
    FakePort port;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"off", ShellPoint{-5000, -5000}}, {"edge", ShellPoint{1920, 0}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::OutOfVisibleArea);
    QCOMPARE(r[1].outcome, WriteOutcome::OutOfVisibleArea);  // right edge is exclusive
    QCOMPARE(port.writeCalls, 0);
}

void WorkspaceShellAdapterTests::writeIsVerifiedOk()
{
    FakePort port;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{100, 100}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::Ok);
    QVERIFY(r[0].observedKnown);
    QCOMPARE(r[0].observed.x, 100);
}

void WorkspaceShellAdapterTests::gridSnapIsReportedNotFailed()
{
    FakePort port;
    port.alignToGrid = true;
    port.snapToGrid8 = true;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{101, 103}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::GridSnapped);
    QCOMPARE(r[0].observed.x, 104);
}

void WorkspaceShellAdapterTests::mismatchWithoutGridIsVerifyMismatch()
{
    FakePort port;
    port.snapToGrid8 = true;  // snapping happens, but align-to-grid is off
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{101, 103}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::VerifyMismatch);
}

void WorkspaceShellAdapterTests::unknownReadBackIsVerifyMismatch()
{
    FakePort port;
    port.hidden["a"] = true;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{100, 100}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::VerifyMismatch);
    QVERIFY(!r[0].observedKnown);
}

void WorkspaceShellAdapterTests::accessDeniedCountsAsFailure()
{
    FakePort port;
    port.writeStatus = ShellStatus::AccessDenied;
    port.writeFailuresLeft = 1;
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", ShellPoint{100, 100}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::ShellCallFailed);
    QCOMPARE(r[0].hr, static_cast<std::int32_t>(0x80070005));
}

void WorkspaceShellAdapterTests::threeFailuresAbortRestOfBatch()
{
    FakePort port;
    port.writeStatus = ShellStatus::CallFailed;
    port.writeFailuresLeft = 3;  // first three writes fail, the rest would succeed
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", {1, 1}}, {"b", {2, 2}}, {"c", {3, 3}}, {"d", {4, 4}}, {"e", {5, 5}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::ShellCallFailed);
    QCOMPARE(r[1].outcome, WriteOutcome::ShellCallFailed);
    QCOMPARE(r[2].outcome, WriteOutcome::ShellCallFailed);
    QCOMPARE(r[3].outcome, WriteOutcome::Aborted);
    QCOMPARE(r[4].outcome, WriteOutcome::Aborted);
    QCOMPARE(port.writeCalls, 3);  // no shell call after the abort
}

void WorkspaceShellAdapterTests::notReadyAbortsBatch()
{
    FakePort port;
    port.writeStatus = ShellStatus::NotReady;
    port.writeFailuresLeft = -1;  // every write reports NotReady
    NativeIconPositionController c(port);
    auto r = c.apply(batch({{"a", {1, 1}}, {"b", {2, 2}}}), enabled());
    QCOMPARE(r[0].outcome, WriteOutcome::NotReady);
    QCOMPARE(r[1].outcome, WriteOutcome::Aborted);
    QCOMPARE(port.writeCalls, 1);
}

void WorkspaceShellAdapterTests::everyCommandGetsOneResult()
{
    FakePort port;
    port.autoArrange = false;
    NativeIconPositionController c(port);
    auto in = batch({{"a", {1, 1}}, {"b", {-9, 9}}, {"c", {2, 2}}});
    auto r = c.apply(in, enabled());
    QCOMPARE(r.size(), in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        QCOMPARE(r[i].key, in[i].key);
    }
}

void WorkspaceShellAdapterTests::monitorStartsWaiting()
{
    ExplorerLifecycleMonitor m(0);
    QCOMPARE(m.state(), DesktopState::Waiting);
    QVERIFY(!m.writesAllowed());
    QVERIFY(!m.takeReconcileRequest());
}

void WorkspaceShellAdapterTests::viewReadyRequestsOneReconcile()
{
    ExplorerLifecycleMonitor m(0);
    m.onViewReady(10);
    QVERIFY(m.writesAllowed());
    QVERIFY(m.takeReconcileRequest());
    QVERIFY(!m.takeReconcileRequest());  // consumed
    m.onViewReady(20);                    // already Ready: no new request
    QVERIFY(!m.takeReconcileRequest());
}

void WorkspaceShellAdapterTests::waitingPastBudgetFails()
{
    ExplorerLifecycleMonitor m(0);
    m.tick(ExplorerLifecycleMonitor::kFailureBudgetMs - 1);
    QCOMPARE(m.state(), DesktopState::Waiting);
    m.tick(ExplorerLifecycleMonitor::kFailureBudgetMs);
    QCOMPARE(m.state(), DesktopState::Failed);
    QVERIFY(!m.writesAllowed());
    m.onViewReady(40000);  // recovery path: a ready view clears Failed
    QVERIFY(m.writesAllowed());
}

void WorkspaceShellAdapterTests::taskbarCreatedRestartsBudget()
{
    ExplorerLifecycleMonitor m(0);
    m.onTaskbarCreated(20000);
    m.tick(40000);  // only 20 s since the restart
    QCOMPARE(m.state(), DesktopState::Waiting);
    m.tick(50000);
    QCOMPARE(m.state(), DesktopState::Failed);
}

void WorkspaceShellAdapterTests::shellFailureFromReadyDropsToWaiting()
{
    ExplorerLifecycleMonitor m(0);
    m.onViewReady(1);
    m.onShellCallFailed(2);
    QCOMPARE(m.state(), DesktopState::Waiting);
    QVERIFY(!m.writesAllowed());
}

QTEST_APPLESS_MAIN(WorkspaceShellAdapterTests)
#include "WorkspaceShellAdapterTests.moc"
