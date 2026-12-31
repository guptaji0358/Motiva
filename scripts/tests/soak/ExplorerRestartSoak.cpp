#include "ExplorerRestartSoak.h"

#include "workspace/NativeIconPositionController.h"

#include <algorithm>
#include <cstdlib>
#include <sstream>

namespace motiva::workspace::soak {

const char* toString(CycleOutcome o)
{
    switch (o) {
    case CycleOutcome::Clean: return "Clean";
    case CycleOutcome::Recovered: return "Recovered";
    case CycleOutcome::NotRecovered: return "NotRecovered";
    case CycleOutcome::NotReady: return "NotReady";
    case CycleOutcome::RestartFailed: return "RestartFailed";
    }
    return "Unknown";
}

namespace {

const ShellItemSnapshot* find(const std::vector<ShellItemSnapshot>& snap, const std::string& key)
{
    for (const ShellItemSnapshot& s : snap) {
        if (s.key == key) return &s;
    }
    return nullptr;
}

bool contains(const std::vector<std::string>& v, const std::string& key)
{
    return std::find(v.begin(), v.end(), key) != v.end();
}

bool near(ShellPoint a, ShellPoint b, int tol)
{
    return std::abs(a.x - b.x) <= tol && std::abs(a.y - b.y) <= tol;
}

std::string esc(const std::string& s)
{
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        if (c == '\n') { o += "\\n"; continue; }
        o += c;
    }
    return o;
}

void strArray(std::ostringstream& o, const std::vector<std::string>& v)
{
    o << '[';
    for (std::size_t i = 0; i < v.size(); ++i) o << (i ? "," : "") << '"' << esc(v[i]) << '"';
    o << ']';
}

ApplyOptions harnessApply(int tol)
{
    ApplyOptions a;
    a.featureEnabled = true;   // harness-only; the app's workspace/enabled flag is not touched
    a.toleranceShellPx = tol;
    return a;
}

} // namespace

ExplorerRestartSoak::ExplorerRestartSoak(IShellPort& port, ISoakEnvironment& env, SoakConfig config)
    : m_port(port), m_env(env), m_cfg(config)
{
}

void ExplorerRestartSoak::note(const std::string& line)
{
    m_report.log.push_back(std::to_string(m_env.nowMs()) + " " + line);
}

std::vector<ShellPoint> ExplorerRestartSoak::planLayout(int count, const DesktopMetrics& m,
                                                        const std::vector<ShellItemSnapshot>& occupied,
                                                        ShellPoint step, int margin)
{
    std::vector<ShellPoint> out;
    if (count <= 0 || step.x <= 0 || step.y <= 0) return out;
    // Column-major from the right edge, so the test block sits away from the default
    // top-left icon column. Cells overlapping a baseline item are skipped.
    for (int x = m.origin.x + m.width - margin - step.x; x >= m.origin.x + margin; x -= step.x) {
        for (int y = m.origin.y + margin; y + step.y <= m.origin.y + m.height - margin; y += step.y) {
            const ShellPoint p{x, y};
            bool taken = false;
            for (const ShellItemSnapshot& s : occupied) {
                if (s.positionKnown && std::abs(s.position.x - p.x) < step.x && std::abs(s.position.y - p.y) < step.y) {
                    taken = true;
                    break;
                }
            }
            if (taken) continue;
            out.push_back(p);
            if (static_cast<int>(out.size()) == count) return out;
        }
    }
    return out;  // fewer than count: caller treats it as a preflight failure
}

bool ExplorerRestartSoak::waitReady(const std::vector<std::string>& required,
                                    std::vector<ShellItemSnapshot>& snap, std::int64_t& elapsedMs)
{
    const std::int64_t start = m_env.nowMs();
    for (;;) {
        snap.clear();
        if (m_port.snapshot(snap).status == ShellStatus::Ok && !snap.empty()) {
            bool all = true;
            for (const std::string& k : required) {
                if (!find(snap, k)) { all = false; break; }
            }
            if (all) { elapsedMs = m_env.nowMs() - start; return true; }
        }
        if (m_env.nowMs() - start >= m_cfg.readyTimeoutMs) {
            elapsedMs = m_env.nowMs() - start;
            return false;
        }
        m_env.sleepMs(m_cfg.pollMs);
    }
}

int ExplorerRestartSoak::applyAndCount(const std::vector<ReconcileWrite>& writes, bool strict)
{
    if (writes.empty()) return 0;
    NativeIconPositionController controller(m_port);
    int ok = 0;
    for (const WriteResult& r : controller.apply(writes, harnessApply(m_cfg.toleranceShellPx))) {
        // Not strict (test layout only): GridSnapped is accepted, because the reference is already
        // the snapped position observed after the first apply. A user icon must land exactly.
        if (r.outcome == WriteOutcome::Ok || (!strict && r.outcome == WriteOutcome::GridSnapped)) ++ok;
        else note("write " + r.key.substr(0, 12) + " -> " + toString(r.outcome));
    }
    return ok;
}

int ExplorerRestartSoak::countBaselineChanged(const std::vector<ShellItemSnapshot>& snap, const char* phase)
{
    int changed = 0;
    for (const ShellItemSnapshot& b : m_baseline) {
        const ShellItemSnapshot* s = find(snap, b.key);
        if (!s) {
            ++changed;
            note(std::string(phase) + " missing " + b.key.substr(0, 12));
        } else if (b.positionKnown && !s->positionKnown) {
            ++changed;
            note(std::string(phase) + " position unreadable " + b.key.substr(0, 12));
        } else if (b.positionKnown && !near(s->position, b.position, m_cfg.toleranceShellPx)) {
            ++changed;
            note(std::string(phase) + " moved " + b.key.substr(0, 12) + " " + std::to_string(b.position.x) + "," +
                 std::to_string(b.position.y) + " -> " + std::to_string(s->position.x) + "," +
                 std::to_string(s->position.y));
        }
    }
    return changed;
}

bool ExplorerRestartSoak::checkBaselineAfterSetup(const char* phase)
{
    m_env.sleepMs(m_cfg.settleMs);
    std::vector<ShellItemSnapshot> snap;
    if (m_port.snapshot(snap).status != ShellStatus::Ok) {
        m_report.abortReason = std::string("setup: shell not ready ") + phase;
        return false;
    }
    const int changed = countBaselineChanged(snap, phase);
    if (changed > m_cfg.maxNonTestItemsMoved) {
        m_report.abortReason = "setup: non-test items moved " + std::string(phase) + ": " + std::to_string(changed);
        return false;
    }
    return true;
}

SoakReport ExplorerRestartSoak::run()
{
    m_report = SoakReport{};
    note("soak start restarts=" + std::to_string(m_cfg.restarts) + " items=" + std::to_string(m_cfg.testItems));

    // 1. Preflight. Nothing is created or written if any check fails.
    std::int64_t elapsed = 0;
    if (!waitReady({}, m_baseline, elapsed)) {
        m_report.abortReason = "preflight: shell not ready";
        note(m_report.abortReason);
        return m_report;
    }
    if (m_port.autoArrangeEnabled()) {
        m_report.abortReason = "preflight: auto-arrange is on (D-008: never changed by the harness)";
        note(m_report.abortReason);
        return m_report;
    }
    const DesktopMetrics metrics = m_port.desktopMetrics();
    const std::vector<ShellPoint> cells =
        planLayout(m_cfg.testItems, metrics, m_baseline, m_cfg.gridStep, m_cfg.layoutMarginPx);
    if (static_cast<int>(cells.size()) < m_cfg.testItems) {
        m_report.abortReason = "preflight: only " + std::to_string(cells.size()) + " free layout cells";
        note(m_report.abortReason);
        return m_report;
    }
    m_report.preflightOk = true;

    // 2. Baseline = original positions (PERSISTENCE section 6).
    m_report.baselineItems = static_cast<int>(m_baseline.size());
    note("baseline items=" + std::to_string(m_baseline.size()) + " snapToGrid=" +
         std::to_string(m_port.alignToGridEnabled() ? 1 : 0) + " step=" + std::to_string(m_cfg.gridStep.x) + "x" +
         std::to_string(m_cfg.gridStep.y));

    // 3. Test items + layout.
    const bool created = m_env.createTestItems(m_cfg.testItems, m_testKeys);
    m_report.testItemsCreated = static_cast<int>(m_testKeys.size());
    std::vector<ShellItemSnapshot> snap;
    if (!created) {
        m_report.abortReason = "setup: test items could not all be created";
    } else if (!waitReady(m_testKeys, snap, elapsed)) {
        m_report.abortReason = "setup: test items did not appear in the shell";
    } else if (checkBaselineAfterSetup("after creating test items")) {
        for (std::size_t i = 0; i < m_testKeys.size(); ++i) {
            m_layout.push_back(ReconcileWrite{m_testKeys[i], cells[i]});
        }
        // Reference = the position the controller verified (Ok) or the grid cell Explorer snapped
        // it to (GridSnapped). Later cycles compare against this reference.
        NativeIconPositionController controller(m_port);
        int placed = 0;
        for (const WriteResult& res : controller.apply(m_layout, harnessApply(m_cfg.toleranceShellPx))) {
            if ((res.outcome == WriteOutcome::Ok || res.outcome == WriteOutcome::GridSnapped) && res.observedKnown) {
                for (ReconcileWrite& w : m_layout) if (w.key == res.key) w.target = res.observed;
                ++placed;
            } else {
                note("layout " + res.key.substr(0, 12) + " -> " + toString(res.outcome));
            }
        }
        m_report.layoutApplied = placed;
        if (placed != static_cast<int>(m_layout.size())) {
            m_report.abortReason = "setup: layout verified for " + std::to_string(placed) + "/" +
                                   std::to_string(m_layout.size()) + " test items";
        } else {
            checkBaselineAfterSetup("after writing the layout");
        }
    }

    // 4-5. Cycles.
    if (m_report.abortReason.empty()) runCycles();
    if (!m_report.abortReason.empty()) note("abort: " + m_report.abortReason);

    // 6. Always clean up and restore.
    restoreAndCleanUp();
    note("soak end");
    return m_report;
}

void ExplorerRestartSoak::runCycles()
{
    int notReadyRun = 0, recoveryFailRun = 0;
    for (int i = 1; i <= m_cfg.restarts; ++i) {
        if (m_env.stopRequested()) { m_report.abortReason = "stop file present"; return; }
        if (i > 1) m_env.sleepMs(m_cfg.spacingMs);

        CycleRecord c;
        c.index = i;
        const std::int64_t t0 = m_env.nowMs();
        if (!m_env.restartExplorer()) {
            c.outcome = CycleOutcome::RestartFailed;
            ++m_report.cyclesRestartFailed;
            m_report.cycles.push_back(c);
            ++m_report.cyclesRun;
            if (++notReadyRun >= m_cfg.maxConsecutiveNotReady) {
                m_report.abortReason = "restart failed " + std::to_string(notReadyRun) + " times in a row";
                return;
            }
            continue;
        }
        m_env.invalidateShell();

        std::vector<ShellItemSnapshot> snap;
        std::int64_t waited = 0;
        // Wait for the user's items too: virtual items can load after the files.
        std::vector<std::string> required = m_testKeys;
        for (const ShellItemSnapshot& b : m_baseline) required.push_back(b.key);
        const bool ready = waitReady(required, snap, waited);
        c.restartMs = m_env.nowMs() - t0;
        if (!ready && !snap.empty()) {
            // Shell answered for the whole budget but items are missing: possible loss.
            for (const std::string& k : m_testKeys) if (!find(snap, k)) ++c.missing;
            c.outcome = CycleOutcome::NotRecovered;
            ++m_report.cyclesNotRecovered;
            m_report.cycles.push_back(c);
            ++m_report.cyclesRun;
            if (c.missing > 0) {
                m_report.abortReason = "test item lost: " + std::to_string(c.missing);
            } else {
                m_report.abortReason = "non-test items missing or moved: " +
                                       std::to_string(countBaselineChanged(snap, "after restart"));
            }
            return;
        }
        if (!ready) {
            c.outcome = CycleOutcome::NotReady;
            ++m_report.cyclesNotReady;
            m_report.cycles.push_back(c);
            ++m_report.cyclesRun;
            if (++notReadyRun >= m_cfg.maxConsecutiveNotReady) {
                m_report.abortReason = "shell not ready " + std::to_string(notReadyRun) + " times in a row";
                return;
            }
            continue;
        }
        notReadyRun = 0;
        m_env.sleepMs(m_cfg.settleMs);
        snap.clear();
        m_port.snapshot(snap);

        std::vector<ReconcileWrite> drifted;
        for (const ReconcileWrite& w : m_layout) {
            const ShellItemSnapshot* s = find(snap, w.key);
            if (!s) { ++c.missing; continue; }
            if (!s->positionKnown || !near(s->position, w.target, m_cfg.toleranceShellPx)) {
                drifted.push_back(w);
            }
        }
        c.drifted = static_cast<int>(drifted.size());
        c.nonTestMoved = countBaselineChanged(snap, "after restart");

        if (c.missing > 0) {
            c.outcome = CycleOutcome::NotRecovered;
            ++m_report.cyclesNotRecovered;
            m_report.cycles.push_back(c);
            ++m_report.cyclesRun;
            m_report.abortReason = "test item lost: " + std::to_string(c.missing);
            return;
        }
        if (drifted.empty()) {
            c.outcome = CycleOutcome::Clean;
            ++m_report.cyclesClean;
            recoveryFailRun = 0;
        } else {
            // Recovery: re-apply only drifted items, verified by the controller.
            const int ok = applyAndCount(drifted, false);
            c.recoveryWritesFailed = c.drifted - ok;
            if (c.recoveryWritesFailed == 0) {
                c.outcome = CycleOutcome::Recovered;
                ++m_report.cyclesRecovered;
                recoveryFailRun = 0;
            } else {
                c.outcome = CycleOutcome::NotRecovered;
                ++m_report.cyclesNotRecovered;
                ++recoveryFailRun;
            }
        }
        m_report.cycles.push_back(c);
        ++m_report.cyclesRun;
        note("cycle " + std::to_string(i) + " " + toString(c.outcome) + " ms=" + std::to_string(c.restartMs) +
             " drift=" + std::to_string(c.drifted) + " otherMoved=" + std::to_string(c.nonTestMoved));

        if (c.nonTestMoved > m_cfg.maxNonTestItemsMoved) {
            m_report.abortReason = "non-test items moved: " + std::to_string(c.nonTestMoved);
            return;
        }
        if (recoveryFailRun >= m_cfg.maxConsecutiveRecoveryFailures) {
            m_report.abortReason = "recovery failed " + std::to_string(recoveryFailRun) + " times in a row";
            return;
        }
    }
}

void ExplorerRestartSoak::restoreAndCleanUp()
{
    RestoreRecord& r = m_report.restore;
    r.attempted = true;
    std::vector<ShellItemSnapshot> snap;
    std::int64_t waited = 0;
    // Prefer a view that has every item loaded; settle for any ready view if one stays away.
    std::vector<std::string> own;
    for (const ShellItemSnapshot& b : m_baseline) own.push_back(b.key);
    if (!waitReady(own, snap, waited) && !waitReady({}, snap, waited)) {
        note("restore: shell not ready; original positions not written, test item loss unknown");
        m_report.testItemsLost = static_cast<int>(m_testKeys.size());  // unknown counts as lost
        for (const ShellItemSnapshot& b : m_baseline) if (b.positionKnown) ++r.failed;
        cleanup();
        return;
    }
    // Loss is decided here, from a ready shell: test items created but absent at the end.
    m_report.testItemsLost = 0;
    for (const std::string& k : m_testKeys) if (!find(snap, k)) ++m_report.testItemsLost;

    // Test files go first: removing them can move icons, so the restore must come after.
    cleanup();
    const std::int64_t gone = m_env.nowMs();
    while (m_env.nowMs() - gone < m_cfg.readyTimeoutMs) {
        snap.clear();
        if (m_port.snapshot(snap).status == ShellStatus::Ok &&
            std::none_of(m_testKeys.begin(), m_testKeys.end(),
                         [&](const std::string& k) { return find(snap, k) != nullptr; })) {
            break;
        }
        m_env.sleepMs(m_cfg.pollMs);
    }
    m_env.sleepMs(m_cfg.settleMs);

    // Write, wait, read again; repeat while something is still off.
    std::vector<std::string> written;
    for (int pass = 0; pass <= m_cfg.maxRestorePasses; ++pass) {
        snap.clear();
        const bool read = m_port.snapshot(snap).status == ShellStatus::Ok;
        std::vector<ReconcileWrite> writes;
        bool absent = false;
        for (const ShellItemSnapshot& b : m_baseline) {
            if (!read || !b.positionKnown) continue;
            const ShellItemSnapshot* s = find(snap, b.key);
            if (!s) absent = true;  // may still be loading: look again
            if (s && !(s->positionKnown && near(s->position, b.position, m_cfg.toleranceShellPx))) {
                writes.push_back(ReconcileWrite{b.key, b.position});
            }
        }
        if ((read && !absent && writes.empty()) || pass == m_cfg.maxRestorePasses) break;
        for (const ReconcileWrite& w : writes) if (!contains(written, w.key)) written.push_back(w.key);
        applyAndCount(writes, true);
        m_env.sleepMs(m_cfg.restoreSettleMs);
    }

    // Verdict from the last read only, never from write results.
    snap.clear();
    const bool read = m_port.snapshot(snap).status == ShellStatus::Ok;
    for (const ShellItemSnapshot& b : m_baseline) {
        if (!b.positionKnown) continue;
        const ShellItemSnapshot* s = find(snap, b.key);
        if (!read) { ++r.failed; continue; }
        if (!s) { r.goneKeys.push_back(b.key); continue; }
        if (!s->positionKnown || !near(s->position, b.position, m_cfg.toleranceShellPx)) ++r.failed;
        else if (contains(written, b.key)) ++r.restored;
        else ++r.alreadyInPlace;
    }
    note("restore: restored=" + std::to_string(r.restored) + " inPlace=" + std::to_string(r.alreadyInPlace) +
         " failed=" + std::to_string(r.failed) + " gone=" + std::to_string(r.goneKeys.size()));
}

void ExplorerRestartSoak::cleanup()
{
    if (m_testKeys.empty()) return;
    m_report.testItemsRemoved = m_env.removeTestItems(m_report.cleanupFailures);
    note("cleanup: removed=" + std::to_string(m_report.testItemsRemoved) +
         " failed=" + std::to_string(m_report.cleanupFailures.size()));
}

std::string SoakReport::toJson() const
{
    std::ostringstream o;
    o << "{\"preflightOk\":" << (preflightOk ? "true" : "false")
      << ",\"abortReason\":\"" << esc(abortReason) << '"'
      << ",\"zeroDataLoss\":" << (zeroDataLoss() ? "true" : "false")
      << ",\"baselineItems\":" << baselineItems << ",\"testItemsCreated\":" << testItemsCreated
      << ",\"layoutApplied\":" << layoutApplied << ",\"cyclesRun\":" << cyclesRun
      << ",\"cyclesClean\":" << cyclesClean << ",\"cyclesRecovered\":" << cyclesRecovered
      << ",\"cyclesNotRecovered\":" << cyclesNotRecovered << ",\"cyclesNotReady\":" << cyclesNotReady
      << ",\"cyclesRestartFailed\":" << cyclesRestartFailed << ",\"testItemsLost\":" << testItemsLost
      << ",\"restore\":{\"attempted\":" << (restore.attempted ? "true" : "false")
      << ",\"restored\":" << restore.restored << ",\"alreadyInPlace\":" << restore.alreadyInPlace
      << ",\"failed\":" << restore.failed << ",\"gone\":" << restore.goneKeys.size() << '}'
      << ",\"testItemsRemoved\":" << testItemsRemoved << ",\"cleanupFailures\":";
    strArray(o, cleanupFailures);
    o << ",\"cycles\":[";
    for (std::size_t i = 0; i < cycles.size(); ++i) {
        const CycleRecord& c = cycles[i];
        o << (i ? "," : "") << "{\"i\":" << c.index << ",\"outcome\":\"" << toString(c.outcome)
          << "\",\"ms\":" << c.restartMs << ",\"drifted\":" << c.drifted << ",\"missing\":" << c.missing
          << ",\"otherMoved\":" << c.nonTestMoved << ",\"recoveryFailed\":" << c.recoveryWritesFailed << '}';
    }
    o << "],\"log\":";
    strArray(o, log);
    o << '}';
    return o.str();
}

} // namespace motiva::workspace::soak
