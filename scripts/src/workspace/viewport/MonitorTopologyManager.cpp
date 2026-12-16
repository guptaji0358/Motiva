#include "workspace/viewport/MonitorTopologyManager.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <unordered_set>

namespace motiva::workspace::viewport {

namespace {

const ScreenInfo* findById(const std::vector<ScreenInfo>& list, const std::string& id)
{
    for (const ScreenInfo& s : list) {
        if (s.id == id) {
            return &s;
        }
    }
    return nullptr;
}

std::string primaryIdOf(const std::vector<ScreenInfo>& list)
{
    for (const ScreenInfo& s : list) {
        if (s.primary) {
            return s.id; // first flagged primary wins
        }
    }
    return std::string();
}

} // namespace

void MonitorTopologyManager::notify(const std::vector<ScreenInfo>& screens, std::int64_t nowMs)
{
    pending_ = normalize(screens);
    lastNotifyMs_ = nowMs;
}

std::optional<TopologyDiff> MonitorTopologyManager::poll(std::int64_t nowMs)
{
    if (!pending_) {
        return std::nullopt;
    }
    // A clock that goes backwards counts as no quiet time yet (keeps the window safe).
    if (nowMs - lastNotifyMs_ < kDebounceMs) {
        return std::nullopt;
    }
    return flush();
}

std::optional<TopologyDiff> MonitorTopologyManager::flush()
{
    if (!pending_) {
        return std::nullopt;
    }
    std::vector<ScreenInfo> next = std::move(*pending_);
    pending_.reset();

    TopologyDiff d = diff(committed_, next);
    committed_ = std::move(next);
    if (d.empty()) {
        return std::nullopt;
    }
    return d;
}

std::vector<ScreenInfo> MonitorTopologyManager::normalize(const std::vector<ScreenInfo>& screens)
{
    std::vector<ScreenInfo> out;
    out.reserve(screens.size());
    std::unordered_set<std::string> seen;
    for (const ScreenInfo& s : screens) {
        if (seen.insert(s.id).second) {
            out.push_back(s);
        }
    }
    return out;
}

TopologyDiff MonitorTopologyManager::diff(const std::vector<ScreenInfo>& before, const std::vector<ScreenInfo>& after)
{
    TopologyDiff d;
    d.previousPrimaryId = primaryIdOf(before);
    d.currentPrimaryId = primaryIdOf(after);
    d.primarySwapped = d.previousPrimaryId != d.currentPrimaryId;

    for (const ScreenInfo& a : after) {
        const ScreenInfo* b = findById(before, a.id);
        if (b == nullptr) {
            d.added.push_back(a.id);
            continue;
        }
        MonitorChange c;
        c.id = a.id;
        c.originChanged = (a.x != b->x) || (a.y != b->y);
        c.resolutionChanged = (a.width != b->width) || (a.height != b->height);
        c.dpiChanged = std::fabs(a.devicePixelRatio - b->devicePixelRatio) > 1e-9;
        if (c.originChanged || c.resolutionChanged || c.dpiChanged) {
            d.changed.push_back(c);
        }
    }
    for (const ScreenInfo& b : before) {
        if (findById(after, b.id) == nullptr) {
            d.removed.push_back(b.id);
        }
    }
    return d;
}

} // namespace motiva::workspace::viewport
