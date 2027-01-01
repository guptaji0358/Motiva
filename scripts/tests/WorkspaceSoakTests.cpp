// M06-T01: Explorer restart soak harness, tested against the in-memory desktop only.
// No Win32, no real Explorer, no files.

#include "soak/ExplorerRestartSoak.h"
#include "soak/SoakFakes.h"

#include <QtTest>

#include <algorithm>

using namespace motiva::workspace;
using namespace motiva::workspace::soak;

namespace {

struct Rig {
    FakeDesktop d;
    FakeSoakEnvironment env{d};
    FakeShellPort port{d};
    SoakConfig cfg;
    std::map<std::string, ShellPoint> userBefore;

    Rig(int users = 10)
    {
        seedUserItems(d, users);
        for (const auto& [k, it] : d.items) userBefore[k] = it.pos;
    }
    SoakReport run() { return ExplorerRestartSoak(port, env, cfg).run(); }
    int leftoverTestItems() const
    {
        return static_cast<int>(std::count_if(d.items.begin(), d.items.end(),
                                               [](const auto& p) { return p.second.ownedByRun; }));
    }
    bool usersUnchanged() const
    {
        for (const auto& [k, pos] : userBefore) {
            auto f = d.items.find(k);
            if (f == d.items.end() || !(f->second.pos == pos)) return false;
        }
        return true;
    }
};

} // namespace

class WorkspaceSoakTests : public QObject {
    Q_OBJECT
private slots:
    void cleanRun100x50();
    void driftIsRecovered();
    void driftWithGridSnapIsRecovered();
    void notReadyOnceIsRecorded();
    void notReadyRepeatedlyAborts();
    void restartFailuresAbort();
    void lostTestItemAbortsAndIsReported();
    void foreignMoveAbortsAndIsRestored();
    void recoveryFailingAborts();
    void stopFileAbortsAndStillCleansUp();
    void autoArrangeAbortsBeforeAnything();
    void tooFewCellsAbortsBeforeAnything();
    void partialCreateStillCleansUp();
    void cleanupRemovesOnlyOwnItems();
    void layoutAvoidsUserItemsAndStaysVisible();
    void neverWritesUnknownKeys();
    void reportJsonHasCounts();
    void restoreLandingElsewhereIsReportedFailed();
    void moveOnCleanupIsRestored();
    void revertedRestoreIsRewritten();
    void setupDisplacementAbortsBeforeRestart();
    void layoutRespectsIconPitch();
};

void WorkspaceSoakTests::cleanRun100x50()
{
    Rig r;
    const SoakReport rep = r.run();
    QVERIFY2(rep.abortReason.empty(), rep.abortReason.c_str());
    QVERIFY(rep.preflightOk);
    QCOMPARE(rep.testItemsCreated, 50);
    QCOMPARE(rep.layoutApplied, 50);
    QCOMPARE(rep.cyclesRun, 100);
    QCOMPARE(rep.cyclesClean, 100);
    QCOMPARE(r.d.restarts, 100);
    QCOMPARE(r.env.invalidations, 100);
    QVERIFY(rep.zeroDataLoss());
    QCOMPARE(rep.restore.alreadyInPlace, 10);
    QCOMPARE(rep.restore.failed, 0);
    QCOMPARE(rep.testItemsRemoved, 50);
    QCOMPARE(r.leftoverTestItems(), 0);
    QVERIFY(r.usersUnchanged());
}

void WorkspaceSoakTests::driftIsRecovered()
{
    Rig r;
    r.d.resetTestPositionsOn = {3, 50, 100};
    const SoakReport rep = r.run();
    QVERIFY2(rep.abortReason.empty(), rep.abortReason.c_str());
    QCOMPARE(rep.cyclesRecovered, 3);
    QCOMPARE(rep.cyclesClean, 97);
    QCOMPARE(rep.cycles[2].outcome, CycleOutcome::Recovered);
    QCOMPARE(rep.cycles[2].drifted, 50);
    QVERIFY(rep.zeroDataLoss());
    QCOMPARE(r.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::driftWithGridSnapIsRecovered()
{
    Rig r;
    r.d.alignToGrid = true;
    r.d.gridPx = 75;
    r.d.resetTestPositionsOn = {7};
    const SoakReport rep = r.run();
    QVERIFY2(rep.abortReason.empty(), rep.abortReason.c_str());
    QCOMPARE(rep.layoutApplied, 50);
    QCOMPARE(rep.cyclesRecovered, 1);
    QCOMPARE(rep.cyclesClean, 99);
}

void WorkspaceSoakTests::notReadyOnceIsRecorded()
{
    Rig r;
    r.d.neverReadyOn = {10};
    const SoakReport rep = r.run();
    QVERIFY2(rep.abortReason.empty(), rep.abortReason.c_str());
    QCOMPARE(rep.cyclesNotReady, 1);
    QCOMPARE(rep.cycles[9].outcome, CycleOutcome::NotReady);
    QVERIFY(rep.cycles[9].restartMs >= r.cfg.readyTimeoutMs);
    QVERIFY(rep.zeroDataLoss());
}

void WorkspaceSoakTests::notReadyRepeatedlyAborts()
{
    Rig r;
    r.d.neverReadyOn = {4, 5, 6};
    const SoakReport rep = r.run();
    QVERIFY(rep.abortReason.find("not ready 3 times") != std::string::npos);
    QCOMPARE(rep.cyclesRun, 6);
    QCOMPARE(rep.testItemsLost, 0);      // not ready is not loss
    QVERIFY(rep.zeroDataLoss());
    QVERIFY(rep.restore.attempted);
    QCOMPARE(rep.restore.failed, 0);   // shell came back; originals verified
    QCOMPARE(r.leftoverTestItems(), 0);
    QVERIFY(r.usersUnchanged());
}

void WorkspaceSoakTests::restartFailuresAbort()
{
    Rig r;
    r.d.restartFailsOn = {2, 3, 4};
    const SoakReport rep = r.run();
    QVERIFY(rep.abortReason.find("restart failed") != std::string::npos);
    QCOMPARE(rep.cyclesRestartFailed, 3);
    QCOMPARE(r.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::lostTestItemAbortsAndIsReported()
{
    Rig r;
    r.d.loseTestItemOn = {20};
    const SoakReport rep = r.run();
    QCOMPARE(rep.abortReason, std::string("test item lost: 1"));
    QCOMPARE(rep.cyclesRun, 20);
    QCOMPARE(rep.cycles[19].outcome, CycleOutcome::NotRecovered);
    QCOMPARE(rep.cycles[19].missing, 1);
    QCOMPARE(rep.testItemsLost, 1);
    QVERIFY(!rep.zeroDataLoss());
    QCOMPARE(rep.testItemsRemoved, 49);
    QCOMPARE(rep.cleanupFailures.size(), std::size_t(1));
    QCOMPARE(r.leftoverTestItems(), 0);
    QVERIFY(r.usersUnchanged());
}

void WorkspaceSoakTests::foreignMoveAbortsAndIsRestored()
{
    Rig r;
    r.d.moveForeignOn = {5};
    const SoakReport rep = r.run();
    QVERIFY(rep.abortReason.find("non-test items moved: 1") != std::string::npos);
    QCOMPARE(rep.cyclesRun, 5);
    QCOMPARE(rep.restore.restored, 1);      // disable-and-restore put it back
    QCOMPARE(rep.restore.alreadyInPlace, 9);
    QVERIFY(r.usersUnchanged());
    QCOMPARE(r.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::recoveryFailingAborts()
{
    Rig r;
    r.d.resetTestPositionsOn = {1, 2, 3, 4};
    r.d.writeRejected = {"soak-test-0"};
    const SoakReport rep = r.run();
    // Layout cannot be verified for soak-test-0, so setup already stops.
    QVERIFY(rep.abortReason.find("setup: layout verified for 49/50") != std::string::npos);
    QCOMPARE(rep.cyclesRun, 0);
    QCOMPARE(r.d.restarts, 0);
    QCOMPARE(r.leftoverTestItems(), 0);

    // Rejection that starts after setup: recovery fails each cycle -> abort after 3.
    Rig r2;
    r2.d.resetTestPositionsOn = {1, 2, 3, 4};
    FakeDesktop& d2 = r2.d;
    r2.cfg.restarts = 10;
    // Wrapper environment: writes to soak-test-0 start failing at the first restart.
    struct Hook : ISoakEnvironment {
        FakeSoakEnvironment& inner; FakeDesktop& d;
        Hook(FakeSoakEnvironment& i, FakeDesktop& dd) : inner(i), d(dd) {}
        bool createTestItems(int c, std::vector<std::string>& k) override { return inner.createTestItems(c, k); }
        int removeTestItems(std::vector<std::string>& f) override { return inner.removeTestItems(f); }
        bool restartExplorer() override { d.writeRejected = {"soak-test-0"}; return inner.restartExplorer(); }
        void invalidateShell() override { inner.invalidateShell(); }
        std::int64_t nowMs() override { return inner.nowMs(); }
        void sleepMs(int ms) override { inner.sleepMs(ms); }
        bool stopRequested() override { return inner.stopRequested(); }
    } hook(r2.env, d2);
    const SoakReport rep2 = ExplorerRestartSoak(r2.port, hook, r2.cfg).run();
    QVERIFY(rep2.abortReason.find("recovery failed 3 times") != std::string::npos);
    QCOMPARE(rep2.cyclesNotRecovered, 3);
    QCOMPARE(rep2.cycles[0].recoveryWritesFailed, 1);
    QVERIFY(rep2.zeroDataLoss());       // position drift is not item loss
    QCOMPARE(r2.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::stopFileAbortsAndStillCleansUp()
{
    Rig r;
    r.env.stopAtCycle = 11;
    const SoakReport rep = r.run();
    QCOMPARE(rep.abortReason, std::string("stop file present"));
    QCOMPARE(rep.cyclesRun, 10);
    QVERIFY(rep.restore.attempted);
    QCOMPARE(rep.testItemsRemoved, 50);
    QCOMPARE(r.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::autoArrangeAbortsBeforeAnything()
{
    Rig r;
    r.d.autoArrange = true;
    const SoakReport rep = r.run();
    QVERIFY(!rep.preflightOk);
    QVERIFY(rep.abortReason.find("auto-arrange") != std::string::npos);
    QCOMPARE(rep.testItemsCreated, 0);
    QCOMPARE(r.d.writes, 0);
    QCOMPARE(r.d.restarts, 0);
    QVERIFY(!rep.restore.attempted);
}

void WorkspaceSoakTests::tooFewCellsAbortsBeforeAnything()
{
    Rig r;
    r.d.metrics = {{0, 0}, 400, 300};
    const SoakReport rep = r.run();
    QVERIFY(rep.abortReason.find("free layout cells") != std::string::npos);
    QCOMPARE(rep.testItemsCreated, 0);
    QCOMPARE(r.d.writes, 0);
}

void WorkspaceSoakTests::partialCreateStillCleansUp()
{
    Rig r;
    r.env.failCreateAfter = 7;
    const SoakReport rep = r.run();
    QVERIFY(rep.abortReason.find("could not all be created") != std::string::npos);
    QCOMPARE(rep.testItemsCreated, 7);
    QCOMPARE(rep.testItemsRemoved, 7);
    QCOMPARE(r.d.restarts, 0);
    QCOMPARE(r.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::cleanupRemovesOnlyOwnItems()
{
    Rig r;
    // A user item whose name looks like a test item must survive.
    r.d.items["soak-test-lookalike"] = {ShellPoint{20, 900}, true, false};
    r.userBefore["soak-test-lookalike"] = ShellPoint{20, 900};
    r.cfg.restarts = 3;
    const SoakReport rep = r.run();
    QVERIFY2(rep.abortReason.empty(), rep.abortReason.c_str());
    QCOMPARE(r.d.deletes, 50);
    QVERIFY(r.d.items.count("soak-test-lookalike") == 1);
    QVERIFY(r.usersUnchanged());
}

void WorkspaceSoakTests::layoutAvoidsUserItemsAndStaysVisible()
{
    const DesktopMetrics m{{-1920, 0}, 3840, 1080};
    std::vector<ShellItemSnapshot> occ{{"u", ShellPoint{1740, 40}, true}};
    const auto cells = ExplorerRestartSoak::planLayout(50, m, occ, {100, 100}, 40);
    QCOMPARE(cells.size(), std::size_t(50));
    for (const ShellPoint& p : cells) {
        QVERIFY(p.x >= m.origin.x && p.x < m.origin.x + m.width);
        QVERIFY(p.y >= m.origin.y && p.y < m.origin.y + m.height);
        QVERIFY(!(std::abs(p.x - 1740) <= 50 && std::abs(p.y - 40) <= 50));
    }
    QCOMPARE(ExplorerRestartSoak::planLayout(50, m, occ, {100, 100}, 40)[0].x, cells[0].x);  // deterministic
}

void WorkspaceSoakTests::neverWritesUnknownKeys()
{
    Rig r;
    r.d.resetTestPositionsOn = {2};
    r.d.moveForeignOn = {};
    r.cfg.restarts = 5;
    r.run();
    for (const std::string& k : r.d.writtenKeys) {
        QVERIFY2(k.rfind("soak-test-", 0) == 0 || r.userBefore.count(k), k.c_str());
    }
}

void WorkspaceSoakTests::reportJsonHasCounts()
{
    Rig r;
    r.cfg.restarts = 2;
    const std::string j = r.run().toJson();
    QVERIFY(j.find("\"cyclesRun\":2") != std::string::npos);
    QVERIFY(j.find("\"zeroDataLoss\":true") != std::string::npos);
    QVERIFY(j.find("\"testItemsRemoved\":50") != std::string::npos);
}

void WorkspaceSoakTests::restoreLandingElsewhereIsReportedFailed()
{
    Rig r;
    r.d.alignToGrid = true;              // a miss reads as GridSnapped; restore must not accept it
    r.d.moveForeignOn = {1};
    r.d.writeRedirected = {"user-0"};
    const SoakReport rep = r.run();
    QCOMPARE(rep.restore.restored, 0);
    QCOMPARE(rep.restore.failed, 1);
    QVERIFY(!rep.zeroDataLoss());
}

void WorkspaceSoakTests::moveOnCleanupIsRestored()
{
    Rig r;
    r.cfg.restarts = 2;
    r.d.moveForeignOnRemove = true;
    const SoakReport rep = r.run();
    QCOMPARE(rep.restore.restored, 1);
    QCOMPARE(rep.restore.failed, 0);
    QVERIFY(r.usersUnchanged());
}

void WorkspaceSoakTests::revertedRestoreIsRewritten()
{
    Rig r;
    r.d.moveForeignOn = {1};
    r.d.revertOnce = {"user-0"};
    const SoakReport rep = r.run();
    QCOMPARE(rep.restore.restored, 1);
    QCOMPARE(rep.restore.failed, 0);
    QVERIFY(r.usersUnchanged());
}

void WorkspaceSoakTests::setupDisplacementAbortsBeforeRestart()
{
    Rig r;
    r.d.moveForeignOnCreate = true;
    const SoakReport rep = r.run();
    QVERIFY(rep.abortReason.find("setup: non-test items moved after creating test items: 1") != std::string::npos);
    QCOMPARE(r.d.restarts, 0);
    QVERIFY(r.usersUnchanged());
    QCOMPARE(r.leftoverTestItems(), 0);
}

void WorkspaceSoakTests::layoutRespectsIconPitch()
{
    const DesktopMetrics m{{0, 0}, 1920, 1080};
    const std::vector<ShellItemSnapshot> occ{{"u", ShellPoint{1800, 100}, true}};
    const auto cells = ExplorerRestartSoak::planLayout(50, m, occ, {95, 122}, 40);
    QCOMPARE(cells.size(), std::size_t(50));
    for (const ShellPoint& p : cells) {
        QVERIFY(!(std::abs(p.x - 1800) < 95 && std::abs(p.y - 100) < 122));
    }
}

QTEST_GUILESS_MAIN(WorkspaceSoakTests)
#include "WorkspaceSoakTests.moc"
