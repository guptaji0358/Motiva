#include "workspace/PositionRestorer.h"

#include <QtGlobal>
#include <QDebug>

#include <cstdlib>
#include <set>

namespace motiva::workspace {

PositionRestorer::PositionRestorer(IShellPort& port, IWrittenPositionStore& store, RestoreOptions options)
    : m_port(port), m_store(store), m_options(options)
{
}

std::size_t PositionRestorer::liveCount() const
{
    std::size_t n = 0;
    for (const auto& [key, record] : m_records) n += record.live ? 1 : 0;
    return n;
}

void PositionRestorer::ensureLoaded()
{
    if (m_loaded) return;
    m_loaded = true;
    for (const LayoutItem& item : m_store.load().items) {
        if (!item.key.empty()) {
            m_records[item.key] = Record{ShellPoint{item.position.x, item.position.y}, false};
        }
    }
}

bool PositionRestorer::observe(Snapshot& out)
{
    std::vector<ShellItemSnapshot> items;
    if (m_port.snapshot(items).status != ShellStatus::Ok || items.empty()) return false;

    std::set<std::string> duplicated;   // ambiguous keys are never matched or written
    for (const ShellItemSnapshot& s : items) {
        if (!out.emplace(s.key, s).second) duplicated.insert(s.key);
    }
    for (const std::string& key : duplicated) out.erase(key);
    return true;
}

bool PositionRestorer::matches(const ShellItemSnapshot& seen, ShellPoint wanted) const
{
    return seen.positionKnown && std::abs(seen.position.x - wanted.x) <= m_options.toleranceShellPx
        && std::abs(seen.position.y - wanted.y) <= m_options.toleranceShellPx;
}

void PositionRestorer::seed(const Snapshot& shell)
{
    m_seeded = true;
    for (auto& [key, record] : m_records) {
        const auto it = shell.find(key);
        record.live = it != shell.end() && matches(it->second, record.position);
    }
}

void PositionRestorer::forgetMoved(const Snapshot& shell)
{
    bool changed = false;
    for (auto it = m_records.begin(); it != m_records.end();) {
        const auto seen = shell.find(it->first);
        if (it->second.live && seen != shell.end() && seen->second.positionKnown
            && !matches(seen->second, it->second.position)) {
            it = m_records.erase(it);
            changed = true;
        } else {
            ++it;
        }
    }
    if (changed) persist();
}

void PositionRestorer::persist()
{
    LayoutSnapshot snapshot;
    for (const auto& [key, record] : m_records) {
        snapshot.items.push_back(LayoutItem{key, WorkspacePoint{record.position.x, record.position.y}});
    }
    if (!m_store.save(snapshot)) {
        qWarning() << "[Workspace] Could not save the written-position record";
    }
}

std::vector<WriteResult> PositionRestorer::write(const std::vector<ReconcileWrite>& batch)
{
    ApplyOptions options;
    options.featureEnabled = m_options.featureEnabled;
    options.toleranceShellPx = m_options.toleranceShellPx;
    NativeIconPositionController controller(m_port);
    return controller.apply(batch, options);
}

std::vector<WriteResult> PositionRestorer::apply(const std::vector<ReconcileWrite>& batch)
{
    if (!m_options.featureEnabled) return write(batch);  // reports FeatureDisabled, no shell call

    ensureLoaded();
    Snapshot shell;  // the port writes only items seen in its latest snapshot
    if (m_restoring || !observe(shell)) {
        std::vector<WriteResult> refused;
        for (const ReconcileWrite& w : batch) {
            WriteResult r;
            r.key = w.key;
            r.target = w.target;
            r.outcome = WriteOutcome::NotReady;
            refused.push_back(r);
        }
        return refused;
    }
    if (!m_seeded) seed(shell); else forgetMoved(shell);

    const std::vector<WriteResult> results = write(batch);
    bool changed = false;
    for (const WriteResult& r : results) {
        const bool landed = (r.outcome == WriteOutcome::Ok || r.outcome == WriteOutcome::GridSnapped)
                            && r.observedKnown && shell.count(r.key) != 0;
        if (landed) {
            m_records[r.key] = Record{r.observed, true};
            changed = true;
        } else if (r.outcome == WriteOutcome::VerifyMismatch || r.outcome == WriteOutcome::ShellCallFailed) {
            changed = m_records.erase(r.key) != 0 || changed;  // where it is now is unknown
        }
    }
    if (changed) persist();
    return results;
}

void PositionRestorer::startRestore(std::int64_t nowMs)
{
    m_monitor.onTaskbarCreated(nowMs);
    m_restoring = true;
    m_readySinceMs = -1;
    m_passes = 0;
}

void PositionRestorer::onExplorerRestarted(std::int64_t nowMs)
{
    if (m_options.featureEnabled && liveCount() != 0) {
        startRestore(nowMs);
    }
}

void PositionRestorer::tick(std::int64_t nowMs)
{
    if (!m_options.featureEnabled) return;
    ensureLoaded();
    if (m_records.empty() || (m_seeded && liveCount() == 0)) {
        m_restoring = false;
        return;
    }
    if (m_restoring) {
        restoreStep(nowMs);
        return;
    }
    Snapshot shell;
    if (!observe(shell)) {
        if (m_seeded) startRestore(nowMs);
        return;
    }
    if (!m_seeded) seed(shell); else forgetMoved(shell);
}

void PositionRestorer::restoreStep(std::int64_t nowMs)
{
    m_monitor.tick(nowMs);
    // Over budget: nothing more is touched until the next TaskbarCreated.
    if (m_monitor.state() == DesktopState::Failed) return;

    Snapshot shell;
    if (!observe(shell)) {
        m_readySinceMs = -1;
        return;
    }
    if (m_readySinceMs < 0) m_readySinceMs = nowMs;

    std::vector<ReconcileWrite> drifted;
    bool allPresent = true;
    for (const auto& [key, record] : m_records) {
        if (!record.live) continue;
        const auto it = shell.find(key);
        if (it == shell.end()) allPresent = false;
        else if (!matches(it->second, record.position)) drifted.push_back(ReconcileWrite{key, record.position});
    }
    const std::int64_t readyFor = nowMs - m_readySinceMs;
    if (readyFor < m_options.settleMs || (!allPresent && readyFor < m_options.partialAfterMs)) return;

    if (drifted.empty() || m_passes >= m_options.maxPasses) {
        // Items that would not stay put are left alone from here on (still stored).
        for (const ReconcileWrite& w : drifted) m_records[w.key].live = false;
        if (!drifted.empty()) {
            qWarning() << "[Workspace] Positions not restored after Explorer restart:" << drifted.size();
        } else {
            qInfo() << "[Workspace] Positions in place after Explorer restart; passes =" << m_passes;
        }
        m_restoring = false;
        m_monitor.onViewReady(nowMs);
        return;
    }

    ++m_passes;
    bool changed = false;
    for (const WriteResult& r : write(drifted)) {
        // Explorer may snap to another grid cell than before: that cell is the new record.
        if (r.outcome == WriteOutcome::GridSnapped && r.observedKnown) {
            m_records[r.key].position = r.observed;
            changed = true;
        }
    }
    if (changed) persist();
    m_readySinceMs = nowMs;  // settle again before checking
}

} // namespace motiva::workspace
