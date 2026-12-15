#pragma once

// M03-T05: connected-mode maths for the Multi-monitor viewport system.
// One shared rectangle spans every connected monitor; a shared point maps to exactly one
// monitor's local offset (and back). Points in gaps, or outside all monitors, are rejected.
// Pure C++: no Qt, no Win32, no shell writes (D-017).
//
// Coordinates: the shared space is the union bounding box of the connected monitors, with
// its top-left corner at (0, 0). Units are device pixels, as ScreenInfo reports them. Each
// monitor occupies the half-open rectangle [originX, originX + width) x [originY, originY + height)
// in shared space. A ViewportCamera can run over the shared space by using sharedBounds()
// as its CameraConfig::bounds.

#include "workspace/Types.h"
#include "workspace/viewport/MonitorTopologyManager.h"

#include <optional>
#include <string>
#include <vector>

namespace motiva::workspace::viewport {

// A point in shared workspace space.
struct SharedPoint {
    int x = 0;
    int y = 0;
};

// A point in one monitor's local space (offset from that monitor's top-left corner).
struct LocalPoint {
    std::string monitorId;
    int x = 0;
    int y = 0;
};

class ConnectedLayout {
public:
    ConnectedLayout() = default;

    // Builds the layout from a normalized or raw monitor list. Duplicate IDs collapse
    // (first wins), as in MonitorTopologyManager::normalize. Monitors with a non-positive
    // width or height are ignored.
    explicit ConnectedLayout(const std::vector<ScreenInfo>& screens);

    // True when at least one usable monitor is present.
    bool isValid() const { return !monitors_.empty(); }

    // Inclusive bounds of the shared rectangle, for use as CameraConfig::bounds.
    // Invalid (max < min) when there are no monitors.
    WorkspaceBounds sharedBounds() const;

    // Shared-space width and height of the union rectangle (0 when empty).
    int sharedWidth() const { return sharedW_; }
    int sharedHeight() const { return sharedH_; }

    // Maps a shared point to the monitor it lies on, as a local offset.
    // Returns nullopt for a point on a gap or outside every monitor.
    std::optional<LocalPoint> toLocal(const SharedPoint& shared) const;

    // Maps a monitor-local point back to shared space. Returns nullopt for an unknown
    // monitor or a local point outside that monitor's [0, width) x [0, height).
    std::optional<SharedPoint> toShared(const std::string& monitorId, int localX, int localY) const;

    // Shared-space origin of a monitor (its top-left corner), nullopt for an unknown ID.
    std::optional<SharedPoint> originOf(const std::string& monitorId) const;

private:
    struct Monitor {
        std::string id;
        int originX = 0; // shared-space origin
        int originY = 0;
        int width = 0;
        int height = 0;
    };

    std::vector<Monitor> monitors_;
    int sharedW_ = 0;
    int sharedH_ = 0;
};

} // namespace motiva::workspace::viewport
