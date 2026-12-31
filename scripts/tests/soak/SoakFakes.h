#pragma once

// In-memory desktop for the M06-T01 soak harness: dry-run mode and unit tests.
// No Win32, no files, no processes. Failure injection is per restart cycle (1-based).

#include "ExplorerRestartSoak.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace motiva::workspace::soak {

struct FakeDesktop {
    struct Item { ShellPoint pos{}; bool known = true; bool ownedByRun = false; };
    std::map<std::string, Item> items;     // ordered: deterministic snapshots
    bool autoArrange = false;
    bool alignToGrid = false;
    int gridPx = 0;                        // > 0: writes snap to this grid
    DesktopMetrics metrics{{0, 0}, 1920, 1080};
    bool ready = true;

    // Injection
    std::set<int> resetTestPositionsOn;    // Explorer "forgets" test positions (moves to column 0)
    std::set<int> neverReadyOn;            // shell not ready within the budget (ready after 35 s)
    std::set<int> restartFailsOn;
    std::set<int> loseTestItemOn;          // first test item disappears
    std::set<int> moveForeignOn;           // first non-test item is moved by "Explorer"
    std::set<std::string> writeRejected;   // writes to these keys fail (E_FAIL)
    std::set<std::string> writeRedirected; // writes land one row (75 px) lower
    std::set<std::string> revertOnce;      // the first write is undone during the next sleep
    bool moveForeignOnCreate = false;      // creating test files displaces a user item
    bool moveForeignOnRemove = false;      // removing test files displaces a user item
    std::map<std::string, ShellPoint> pendingRevert;
    int restartLatencyMs = 2000;

    // Counters for assertions
    int restarts = 0;
    int writes = 0;
    int deletes = 0;
    std::vector<std::string> writtenKeys;
    std::int64_t now = 0;
    std::int64_t readyAt = 0;
    int cycle = 0;
};

class FakeShellPort final : public IShellPort {
public:
    explicit FakeShellPort(FakeDesktop& d) : m_d(d) {}

    ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out) override
    {
        out.clear();
        if (!isReady()) return {ShellStatus::NotReady, 0};
        for (const auto& [k, it] : m_d.items) out.push_back({k, it.pos, it.known});
        return {};
    }
    ShellCallResult readPosition(const std::string& key, ShellPoint& out, bool& known) override
    {
        known = false;
        if (!isReady()) return {ShellStatus::NotReady, 0};
        auto f = m_d.items.find(key);
        if (f == m_d.items.end()) return {};
        out = f->second.pos;
        known = f->second.known;
        return {};
    }
    ShellCallResult writePosition(const std::string& key, ShellPoint t) override
    {
        if (!isReady()) return {ShellStatus::NotReady, 0};
        if (m_d.writeRejected.count(key)) return {ShellStatus::CallFailed, static_cast<std::int32_t>(0x80004005)};
        auto f = m_d.items.find(key);
        if (f == m_d.items.end()) return {};
        if (m_d.gridPx > 0) {
            t.x = (t.x / m_d.gridPx) * m_d.gridPx;
            t.y = (t.y / m_d.gridPx) * m_d.gridPx;
        }
        if (m_d.writeRedirected.count(key)) t.y += 75;
        if (m_d.revertOnce.erase(key)) m_d.pendingRevert[key] = f->second.pos;
        f->second.pos = t;
        f->second.known = true;
        ++m_d.writes;
        m_d.writtenKeys.push_back(key);
        return {};
    }
    bool autoArrangeEnabled() override { return m_d.autoArrange; }
    bool alignToGridEnabled() override { return m_d.alignToGrid; }
    DesktopMetrics desktopMetrics() override { return m_d.metrics; }

private:
    bool isReady() const
    {
        if (!m_d.ready) return false;
        return m_d.now >= m_d.readyAt;
    }
    FakeDesktop& m_d;
};

class FakeSoakEnvironment final : public ISoakEnvironment {
public:
    explicit FakeSoakEnvironment(FakeDesktop& d) : m_d(d) {}

    int failCreateAfter = -1;   // create only this many, then report failure
    int stopAtCycle = -1;       // stopRequested() true when this cycle is about to start

    bool createTestItems(int count, std::vector<std::string>& keys) override
    {
        for (int i = 0; i < count; ++i) {
            if (failCreateAfter >= 0 && i >= failCreateAfter) return false;
            const std::string k = "soak-test-" + std::to_string(i);
            m_d.items[k] = {ShellPoint{10, 10 + 5 * i}, true, true};
            keys.push_back(k);
            m_created.push_back(k);
        }
        if (m_d.moveForeignOnCreate) moveFirstForeign();
        return true;
    }
    int removeTestItems(std::vector<std::string>& failures) override
    {
        int n = 0;
        for (const std::string& k : m_created) {
            auto f = m_d.items.find(k);
            if (f == m_d.items.end()) { failures.push_back(k + ": not found"); continue; }
            if (!f->second.ownedByRun) { failures.push_back(k + ": not owned"); continue; }
            m_d.items.erase(f);
            ++m_d.deletes;
            ++n;
        }
        m_created.clear();
        if (m_d.moveForeignOnRemove) moveFirstForeign();
        return n;
    }
    bool restartExplorer() override
    {
        ++m_d.cycle;
        if (m_d.restartFailsOn.count(m_d.cycle)) return false;
        ++m_d.restarts;
        // "Never ready" = longer than the 30 s budget; the shell comes back later.
        m_d.readyAt = m_d.now + (m_d.neverReadyOn.count(m_d.cycle) ? 35000 : m_d.restartLatencyMs);
        if (m_d.resetTestPositionsOn.count(m_d.cycle)) {
            int i = 0;
            for (auto& [k, it] : m_d.items) if (it.ownedByRun) it.pos = {10, 10 + 5 * i++};
        }
        if (m_d.loseTestItemOn.count(m_d.cycle)) {
            for (auto it = m_d.items.begin(); it != m_d.items.end(); ++it) {
                if (it->second.ownedByRun) { m_d.items.erase(it); break; }
            }
        }
        if (m_d.moveForeignOn.count(m_d.cycle)) {
            moveFirstForeign();
        }
        return true;
    }
    void invalidateShell() override { ++invalidations; }
    std::int64_t nowMs() override { return m_d.now; }
    void sleepMs(int ms) override
    {
        m_d.now += ms;
        for (const auto& [k, pos] : m_d.pendingRevert) m_d.items[k].pos = pos;
        m_d.pendingRevert.clear();
    }
    bool stopRequested() override { return stopAtCycle >= 0 && m_d.cycle + 1 >= stopAtCycle; }

    int invalidations = 0;

private:
    void moveFirstForeign()
    {
        for (auto& [k, it] : m_d.items) if (!it.ownedByRun) { it.pos.x += 300; break; }
    }
    FakeDesktop& m_d;
    std::vector<std::string> m_created;
};

// Fills a fake desktop with `n` user items in the default top-left column.
inline void seedUserItems(FakeDesktop& d, int n)
{
    for (int i = 0; i < n; ++i) {
        d.items["user-" + std::to_string(i)] = {ShellPoint{20, 20 + 100 * i}, true, false};
    }
}

} // namespace motiva::workspace::soak
