#pragma once

// M03-T02: pure monitor topology tracking for the Multi-monitor viewport system.
// Takes screen snapshots from the caller (the Qt app feeds it QGuiApplication::screens()),
// diffs them against the last committed topology, and debounces rapid or duplicate
// topology events. No Qt, no Win32, no COM. Writes nothing to the shell (D-017).

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace motiva::workspace::viewport {

// One monitor as the caller reports it. `id` must be stable across reconnects (R-07);
// the Qt caller uses the screen's device name. Geometry is in device pixels.
struct ScreenInfo {
    std::string id;
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
    double devicePixelRatio = 1.0;
    bool primary = false;
};

// Per-monitor change for a monitor present in both snapshots.
struct MonitorChange {
    std::string id;
    bool originChanged = false;
    bool resolutionChanged = false;
    bool dpiChanged = false;
};

// Difference between two committed topologies.
struct TopologyDiff {
    std::vector<std::string> added;
    std::vector<std::string> removed;
    std::vector<MonitorChange> changed;
    bool primarySwapped = false;
    std::string previousPrimaryId; // empty when there was no primary
    std::string currentPrimaryId;  // empty when there is no primary

    bool empty() const
    {
        return added.empty() && removed.empty() && changed.empty() && !primarySwapped;
    }
};

class MonitorTopologyManager {
public:
    // Debounce window: a topology event is committed only after this much quiet time (ms).
    static constexpr std::int64_t kDebounceMs = 500;

    MonitorTopologyManager() = default;

    // Reports a topology snapshot observed at `nowMs` (monotonic milliseconds from the caller).
    // Does not commit: the snapshot is held as pending and the debounce timer restarts.
    void notify(const std::vector<ScreenInfo>& screens, std::int64_t nowMs);

    // Commits the pending snapshot once kDebounceMs has passed since the last notify.
    // Returns the diff against the previously committed topology when it is non-empty,
    // otherwise nullopt (nothing pending, still inside the window, or no real change).
    std::optional<TopologyDiff> poll(std::int64_t nowMs);

    // Commits any pending snapshot immediately, ignoring the window (for shutdown or tests).
    std::optional<TopologyDiff> flush();

    bool hasPending() const { return pending_.has_value(); }
    const std::vector<ScreenInfo>& committed() const { return committed_; }

    // Returns a copy of `screens` with duplicate IDs removed (first occurrence wins).
    // Used for every snapshot, so identical IDs never produce two monitors.
    static std::vector<ScreenInfo> normalize(const std::vector<ScreenInfo>& screens);

    // Pure diff of two normalized snapshots. Exposed so callers and tests can use it directly.
    static TopologyDiff diff(const std::vector<ScreenInfo>& before, const std::vector<ScreenInfo>& after);

private:
    std::vector<ScreenInfo> committed_;
    std::optional<std::vector<ScreenInfo>> pending_;
    std::int64_t lastNotifyMs_ = 0;
};

} // namespace motiva::workspace::viewport
