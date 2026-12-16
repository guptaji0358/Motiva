#pragma once

// M03-T04: viewport mode controller for the Multi-monitor viewport system.
// Switches between three modes: Independent (one viewport record per monitor), Connected
// (one shared camera across monitors) and Hybrid (both held in memory). Pure C++: no Qt,
// no Win32, no shell writes (D-017). A mode switch never calls IconWriter.
//
// Reversibility: leaving Independent snapshots the per-monitor records in memory
// (MonitorViewportManager::serialize). Entering Independent again restores that snapshot,
// so the records come back exactly as they were when the mode was left.

#include "workspace/viewport/MonitorTopologyManager.h"
#include "workspace/viewport/MonitorViewportManager.h"
#include "workspace/viewport/ViewportCamera.h"

#include <cstdint>
#include <string>
#include <vector>

namespace motiva::workspace::viewport {

enum class ViewportMode {
    Independent,
    Connected,
    Hybrid,
};

// Shell-write boundary. The controller holds it so that icon writes can only ever come
// from an explicit caller path; no mode switch or topology update invokes it (M03 rule:
// mode switches perform zero icon/shell writes). Implementations live outside the pure
// layer.
class IconWriter {
public:
    virtual ~IconWriter() = default;
    virtual void writeIconLayout(const std::string& layoutId) = 0;
};

class ViewportModeController {
public:
    ViewportModeController(const CameraConfig& config,
                           MonitorTopologyManager& topology,
                           MonitorViewportManager& viewports,
                           IconWriter& icons);

    ViewportMode mode() const { return mode_; }

    // Switches to `target`. Returns false (and changes nothing) when already in that mode.
    // Never calls IconWriter. Entering Independent restores the records snapshotted when
    // Independent was last left.
    bool setMode(ViewportMode target);

    // Reports a raw topology snapshot at `nowMs` (monotonic ms). Debounced by
    // MonitorTopologyManager; nothing is committed until pollTopology sees the window pass.
    void notifyTopology(const std::vector<ScreenInfo>& screens, std::int64_t nowMs);

    // Commits a pending topology once it is quiet for the debounce window, then syncs the
    // per-monitor records to it. Returns true when a change was committed.
    bool pollTopology(std::int64_t nowMs);

    // Shared camera used by Connected and Hybrid modes.
    ViewportCamera& sharedCamera() { return shared_; }
    const ViewportCamera& sharedCamera() const { return shared_; }

    bool hasIndependentSnapshot() const { return hasSnapshot_; }

private:
    ViewportMode mode_ = ViewportMode::Independent;
    MonitorTopologyManager& topology_;
    MonitorViewportManager& viewports_;
    IconWriter& icons_;
    ViewportCamera shared_;
    std::string independentSnapshot_;
    bool hasSnapshot_ = false;
};

} // namespace motiva::workspace::viewport
