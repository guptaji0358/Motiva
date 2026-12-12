#pragma once

// Desktop lifecycle state machine (M02-T07, WINDOWS_SHELL_INTEGRATION §5). Pure: time is passed in.
//
//  - TaskbarCreated or a shell call failure: discard handles, state Waiting, reconcile later.
//  - Waiting past the 30 s budget: state Failed. Writes stop and a status is surfaced. No loop.
//  - Ready is reached only by onViewReady(), after the caller has re-acquired the folder view.
//  - Writes are allowed only in Ready, and each return to Ready requests one reconcile.

#include <cstdint>

namespace motiva::workspace {

enum class DesktopState { Waiting, Ready, Failed };

class ExplorerLifecycleMonitor {
public:
    static constexpr std::int64_t kFailureBudgetMs = 30000;

    // Start in Waiting: the view has not been acquired yet.
    explicit ExplorerLifecycleMonitor(std::int64_t nowMs);

    void onTaskbarCreated(std::int64_t nowMs);
    void onShellCallFailed(std::int64_t nowMs);
    void onViewReady(std::int64_t nowMs);   // view re-acquired and ItemCount succeeded
    void tick(std::int64_t nowMs);          // call periodically; enforces the failure budget

    DesktopState state() const { return m_state; }
    bool writesAllowed() const { return m_state == DesktopState::Ready; }
    // True once after each transition into Ready; the caller then runs one reconcile.
    bool takeReconcileRequest();

private:
    void enterWaiting(std::int64_t nowMs);

    DesktopState m_state = DesktopState::Waiting;
    std::int64_t m_waitingSinceMs = 0;
    bool m_reconcileRequested = false;
};

} // namespace motiva::workspace
