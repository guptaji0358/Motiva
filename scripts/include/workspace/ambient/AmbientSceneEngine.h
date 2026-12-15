#pragma once

// M05-T01: pure ambient scene engine for the Living Workspace. For each monitor it builds an
// AmbientScene as plain data: the visible rectangle in workspace units, and every region that
// intersects that rectangle, with its outline in monitor-local pixels and its label text.
// Nothing is drawn here. Pure C++: no Qt, no Win32, no shell writes (D-017).
//
// Inputs:
//   - MonitorViewportManager: one camera record per monitor ID (centre, zoom, surface).
//   - SpatialRegionManager: region rectangles in workspace units (half-open, see
//     organization/SpatialRegionManager.h).
//   - ScreenInfo list: the monitor set and its pixel size (monitor geometry).
//
// Geometry:
//   - Visible rect (workspace units) comes from ViewportCamera::visibleRect().
//   - A region is included only when its open interior meets the visible rect (edges that
//     merely touch do not count). Partly visible regions are clipped to the visible rect.
//   - Outline in monitor-local pixels: (workspaceX - visible.x) * zoom, and likewise for y.
//     Each edge is rounded to the nearest whole pixel (std::lround), so the outline is
//     [left, right) x [top, bottom) in pixels.
//   - A monitor with no viewport record gets an empty scene (hasViewport == false), not an error.
//   - Labels are copied unchanged.

#include "workspace/organization/SpatialRegionManager.h"
#include "workspace/viewport/MonitorTopologyManager.h"
#include "workspace/viewport/MonitorViewportManager.h"
#include "workspace/viewport/ViewportCamera.h"

#include <string>
#include <vector>

namespace motiva::workspace::ambient {

// Integer rectangle in monitor-local pixels (origin at the monitor's top-left corner).
struct PixelRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    bool operator==(const PixelRect& other) const
    {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }
};

// One region that intersects a monitor's visible rectangle.
struct AmbientRegion {
    organization::RegionId id = 0;
    std::string label;        // copied unchanged from the region
    PixelRect outline;        // monitor-local pixels, clipped to the view
};

// The ambient data for one monitor.
struct AmbientScene {
    std::string monitorId;
    int widthPx = 0;          // monitor pixel size, from ScreenInfo
    int heightPx = 0;
    bool hasViewport = false; // false when the monitor has no viewport record (empty scene)
    viewport::ViewRect visible;   // visible rectangle in workspace units (zero when no record)
    std::vector<AmbientRegion> regions; // ascending region id
};

class AmbientSceneEngine {
public:
    // Builds one scene per monitor in `screens`, in the same order. Duplicate monitor IDs in
    // `screens` yield only the first occurrence (as MonitorTopologyManager::normalize does).
    static std::vector<AmbientScene> buildScenes(const viewport::MonitorViewportManager& viewports,
                                                 const organization::SpatialRegionManager& regions,
                                                 const std::vector<viewport::ScreenInfo>& screens);

    // Builds the scene for a single monitor. Pure: the inputs are not changed.
    static AmbientScene buildScene(const viewport::MonitorViewportManager& viewports,
                                   const organization::SpatialRegionManager& regions,
                                   const viewport::ScreenInfo& screen);
};

} // namespace motiva::workspace::ambient
