#pragma once

// M06-T01 Explorer restart soak harness (test code, not part of the Motiva app).
//
// Pure C++ (D-007): no Win32/COM here. The real desktop is reached only through two interfaces:
//   IShellPort       (scripts/include/workspace/ShellPort.h) - snapshot / read / write positions
//   ISoakEnvironment (below) - create/remove the harness's own test items, restart Explorer, clock
// Dry-run uses in-memory fakes for both (SoakFakes.h), so no desktop is touched.
//
// Run order (every step is recorded in SoakReport):
//   1. Preflight: shell ready, auto-arrange off. Failure -> abort before anything is created.
//   2. Baseline: snapshot of every existing item ("original positions", PERSISTENCE section 6).
//   3. Create N test items (only these may ever be removed), then write the test layout and verify.
//   4. Cycle 1..R: restart Explorer, wait until the shell is ready and all test items are visible,
//      settle, compare test items with the layout and other items with the baseline.
//      Drift -> one recovery attempt (re-apply layout, verify). Each failure + recovery is recorded.
//   5. Abort conditions (checked every cycle): stop file, shell not ready within budget K times in a
//      row, a test item lost, a non-test item moved more than allowed, recovery failing K times in a row.
//   6. Always (also after abort): remove only this run's test items, then "disable and restore":
//      write original positions back for items that still exist, wait, read again and retry.
//      "restored" counts only what the final read shows at its original position.
// The baseline is also checked after the test files are created and after the layout is written.
//
// Nothing is ever written for an item that was not in the baseline or created by this run.

#include "workspace/ShellPort.h"

#include <cstdint>
#include <string>
#include <vector>

namespace motiva::workspace::soak {

// Everything the harness needs besides the shell port.
class ISoakEnvironment {
public:
    virtual ~ISoakEnvironment() = default;

    // Creates `count` test items owned by this run. Returns their identity keys (same key
    // function the port uses). Returns false if any could not be created; already-created ones
    // stay listed in `keys` so cleanup can remove them.
    virtual bool createTestItems(int count, std::vector<std::string>& keys) = 0;
    // Removes only items this run created. Returns the number removed; `failures` gets the rest.
    virtual int removeTestItems(std::vector<std::string>& failures) = 0;

    // Ends and restarts the shell. Returns false if the restart could not be started.
    virtual bool restartExplorer() = 0;
    // Drop cached shell handles (NativeDesktopPort::invalidate). Called after each restart.
    virtual void invalidateShell() = 0;

    virtual std::int64_t nowMs() = 0;
    virtual void sleepMs(int ms) = 0;
    // Operator abort (stop file present).
    virtual bool stopRequested() = 0;
};

struct SoakConfig {
    int restarts = 100;
    int testItems = 50;
    int readyTimeoutMs = 30000;          // matches ExplorerLifecycleMonitor::kFailureBudgetMs
    int pollMs = 500;
    int settleMs = 3000;                 // after ready, before reading positions (R-16)
    int spacingMs = 5000;                // between cycles (R-16: no rapid restarts)
    int toleranceShellPx = 2;
    int maxConsecutiveNotReady = 3;
    int maxConsecutiveRecoveryFailures = 3;
    int maxNonTestItemsMoved = 0;        // > this many baseline items moved -> abort
    int restoreSettleMs = 10000;         // wait before the restore is read back
    int maxRestorePasses = 3;
    ShellPoint gridStep{100, 100};       // test layout grid; live mode uses Explorer's icon spacing
    int layoutMarginPx = 40;
};

enum class CycleOutcome {
    Clean,           // all test items where the layout put them
    Recovered,       // drift seen, re-apply verified
    NotRecovered,    // drift seen, re-apply did not verify
    NotReady,        // shell not ready within the budget
    RestartFailed    // could not start the restart
};
const char* toString(CycleOutcome o);

struct CycleRecord {
    int index = 0;
    CycleOutcome outcome = CycleOutcome::Clean;
    std::int64_t restartMs = 0;          // time from restart request to shell ready
    int drifted = 0;                     // test items off the layout after restart
    int missing = 0;                     // test items not in the snapshot after restart
    int nonTestMoved = 0;                // baseline items whose position changed vs baseline
    int recoveryWritesFailed = 0;
    std::vector<std::string> notes;
};

struct RestoreRecord {
    bool attempted = false;
    int restored = 0;                    // verified back at original position
    int alreadyInPlace = 0;
    int failed = 0;
    std::vector<std::string> goneKeys;   // in baseline, no longer present (reported, not an error of ours)
};

struct SoakReport {
    bool preflightOk = false;
    std::string abortReason;             // empty when the run completed
    int baselineItems = 0;
    int testItemsCreated = 0;
    int layoutApplied = 0;               // test items verified at layout after first apply
    int cyclesRun = 0;
    int cyclesClean = 0, cyclesRecovered = 0, cyclesNotRecovered = 0, cyclesNotReady = 0,
        cyclesRestartFailed = 0;
    int testItemsLost = 0;               // created but missing at the end of the soak
    std::vector<CycleRecord> cycles;
    RestoreRecord restore;
    int testItemsRemoved = 0;
    std::vector<std::string> cleanupFailures;
    std::vector<std::string> log;

    bool zeroDataLoss() const { return testItemsLost == 0 && restore.failed == 0 && restore.goneKeys.empty(); }
    // A pass needs every requested restart to have happened and recovered, and nothing left behind.
    bool succeeded(int restarts) const
    {
        return abortReason.empty() && zeroDataLoss() && cleanupFailures.empty() &&
               cyclesClean + cyclesRecovered == restarts;
    }
    std::string toJson() const;
};

class ExplorerRestartSoak {
public:
    ExplorerRestartSoak(IShellPort& port, ISoakEnvironment& env, SoakConfig config);

    SoakReport run();

    // Test layout: a grid inside the visible desktop that avoids baseline item positions.
    // Pure and deterministic; public for unit tests.
    static std::vector<ShellPoint> planLayout(int count, const DesktopMetrics& metrics,
                                              const std::vector<ShellItemSnapshot>& occupied,
                                              ShellPoint step, int marginPx);

private:
    bool waitReady(const std::vector<std::string>& required, std::vector<ShellItemSnapshot>& snap,
                   std::int64_t& elapsedMs);
    // strict: only an exact read-back counts (a grid snap is a failure).
    int applyAndCount(const std::vector<ReconcileWrite>& writes, bool strict);
    // Baseline items moved or missing in `snap`; each one is logged with its positions.
    int countBaselineChanged(const std::vector<ShellItemSnapshot>& snap, const char* phase);
    bool checkBaselineAfterSetup(const char* phase);
    void runCycles();
    void restoreAndCleanUp();
    void cleanup();
    void note(const std::string& line);

    IShellPort& m_port;
    ISoakEnvironment& m_env;
    SoakConfig m_cfg;
    SoakReport m_report;
    std::vector<ShellItemSnapshot> m_baseline;
    std::vector<std::string> m_testKeys;
    std::vector<ReconcileWrite> m_layout;
};

} // namespace motiva::workspace::soak
