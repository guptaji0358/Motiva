#include "workspace/ExplorerLifecycleMonitor.h"

namespace motiva::workspace {

ExplorerLifecycleMonitor::ExplorerLifecycleMonitor(std::int64_t nowMs)
{
    enterWaiting(nowMs);
}

void ExplorerLifecycleMonitor::enterWaiting(std::int64_t nowMs)
{
    m_state = DesktopState::Waiting;
    m_waitingSinceMs = nowMs;
}

void ExplorerLifecycleMonitor::onTaskbarCreated(std::int64_t nowMs)
{
    enterWaiting(nowMs);
}

void ExplorerLifecycleMonitor::onShellCallFailed(std::int64_t nowMs)
{
    // A failure while Ready drops to Waiting. A failure while Failed keeps the failed state.
    if (m_state == DesktopState::Ready) {
        enterWaiting(nowMs);
    }
}

void ExplorerLifecycleMonitor::onViewReady(std::int64_t)
{
    if (m_state != DesktopState::Ready) {
        m_state = DesktopState::Ready;
        m_reconcileRequested = true;
    }
}

void ExplorerLifecycleMonitor::tick(std::int64_t nowMs)
{
    if (m_state == DesktopState::Waiting && nowMs - m_waitingSinceMs >= kFailureBudgetMs) {
        m_state = DesktopState::Failed;
    }
}

bool ExplorerLifecycleMonitor::takeReconcileRequest()
{
    const bool requested = m_reconcileRequested;
    m_reconcileRequested = false;
    return requested;
}

} // namespace motiva::workspace
