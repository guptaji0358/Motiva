#pragma once

// Puts back the icon positions Motiva wrote after Explorer restarts (TASK-032). Pure logic over
// IShellPort and IWrittenPositionStore; time is passed in.
//
// Rules:
//  - Only items written through apply() and verified are ever remembered or moved.
//  - No write at startup (D-009): a stored record is "live" only if its item still sits at the
//    recorded position on the first observation. Others are kept in the store, never restored.
//  - While tracking, a live item found elsewhere was moved by someone else: it is forgotten.
//  - A restart is seen as onExplorerRestarted() (TaskbarCreated) or a failed snapshot. A failed
//    snapshot comes before any observation of the new desktop (the old view is dead), so reset
//    positions are not mistaken for user moves. NOT verified on a live desktop.
//  - After a restart: wait until the live items are back (or partialAfterMs), settle, write only
//    the drifted ones, and check again; at most maxPasses writes, within the 30 s budget of
//    ExplorerLifecycleMonitor. No live record: no shell call at all.
//
// Limit: a user move made after the last observation before a restart is overwritten.

#include "workspace/ExplorerLifecycleMonitor.h"
#include "workspace/NativeIconPositionController.h"
#include "workspace/ShellPort.h"
#include "workspace/WrittenPositionStore.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace motiva::workspace {

struct RestoreOptions {
    bool featureEnabled = false;     // workspace/enabled; default off
    std::int64_t settleMs = 3000;    // quiet time on a ready shell before writing
    std::int64_t partialAfterMs = 10000;  // then restore without the items still absent
    int maxPasses = 3;
    int toleranceShellPx = 2;
};

class PositionRestorer {
public:
    PositionRestorer(IShellPort& port, IWrittenPositionStore& store, RestoreOptions options);

    // The only way a position becomes remembered. Refused (NotReady) while restoring.
    std::vector<WriteResult> apply(const std::vector<ReconcileWrite>& batch);

    void onExplorerRestarted(std::int64_t nowMs);
    void tick(std::int64_t nowMs);   // call periodically

    bool restoring() const { return m_restoring; }
    std::size_t liveCount() const;

private:
    struct Record {
        ShellPoint position{};
        bool live = false;
    };
    using Snapshot = std::map<std::string, ShellItemSnapshot>;

    void ensureLoaded();
    bool observe(Snapshot& out);            // false: shell not usable
    void seed(const Snapshot& shell);
    void forgetMoved(const Snapshot& shell);
    void startRestore(std::int64_t nowMs);
    void restoreStep(std::int64_t nowMs);
    std::vector<WriteResult> write(const std::vector<ReconcileWrite>& batch);
    bool matches(const ShellItemSnapshot& seen, ShellPoint wanted) const;
    void persist();

    IShellPort& m_port;
    IWrittenPositionStore& m_store;
    RestoreOptions m_options;
    ExplorerLifecycleMonitor m_monitor{0};
    std::map<std::string, Record> m_records;
    bool m_loaded = false;
    bool m_seeded = false;
    bool m_restoring = false;
    std::int64_t m_readySinceMs = -1;
    int m_passes = 0;
};

} // namespace motiva::workspace
