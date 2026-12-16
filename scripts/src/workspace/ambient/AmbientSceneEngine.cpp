// M05-T01: pure ambient scene engine. See AmbientSceneEngine.h for the geometry rules.

#include "workspace/ambient/AmbientSceneEngine.h"

#include <algorithm>
#include <cmath>

namespace motiva::workspace::ambient {

namespace {

// Rounds a monitor-local edge to whole pixels.
int toPixel(double value)
{
    return static_cast<int>(std::lround(value));
}

} // namespace

AmbientScene AmbientSceneEngine::buildScene(const viewport::MonitorViewportManager& viewports,
                                            const organization::SpatialRegionManager& regions,
                                            const viewport::ScreenInfo& screen)
{
    AmbientScene scene;
    scene.monitorId = screen.id;
    scene.widthPx = screen.width;
    scene.heightPx = screen.height;

    const viewport::MonitorViewportRecord* record = viewports.record(screen.id);
    if (record == nullptr) {
        // No viewport record: empty scene, not an error.
        return scene;
    }

    scene.hasViewport = true;
    const viewport::ViewRect view = record->camera.visibleRect();
    scene.visible = view;

    const double zoom = record->camera.zoom();
    const double viewRight = view.x + view.w;
    const double viewBottom = view.y + view.h;

    for (const organization::SpatialRegion& region : regions.list()) {
        // Region covers [minX, maxX) x [minY, maxY) in workspace units (half-open).
        const double regionRight = static_cast<double>(region.bounds.maxX);
        const double regionBottom = static_cast<double>(region.bounds.maxY);
        const double regionLeft = static_cast<double>(region.bounds.minX);
        const double regionTop = static_cast<double>(region.bounds.minY);

        // Clip to the visible rectangle.
        const double left = std::max(regionLeft, view.x);
        const double top = std::max(regionTop, view.y);
        const double right = std::min(regionRight, viewRight);
        const double bottom = std::min(regionBottom, viewBottom);
        if (!(right > left && bottom > top)) {
            continue; // no interior intersection with the view
        }

        // Monitor-local pixel outline of the clipped part.
        AmbientRegion item;
        item.id = region.id;
        item.label = region.label;
        item.outline.x = toPixel((left - view.x) * zoom);
        item.outline.y = toPixel((top - view.y) * zoom);
        item.outline.width = toPixel((right - view.x) * zoom) - item.outline.x;
        item.outline.height = toPixel((bottom - view.y) * zoom) - item.outline.y;

        // A sliver that rounds to zero pixels is not drawable; leave it out.
        if (item.outline.width <= 0 || item.outline.height <= 0) {
            continue;
        }
        scene.regions.push_back(std::move(item));
    }
    return scene;
}

std::vector<AmbientScene> AmbientSceneEngine::buildScenes(const viewport::MonitorViewportManager& viewports,
                                                          const organization::SpatialRegionManager& regions,
                                                          const std::vector<viewport::ScreenInfo>& screens)
{
    std::vector<AmbientScene> scenes;
    const std::vector<viewport::ScreenInfo> unique = viewport::MonitorTopologyManager::normalize(screens);
    scenes.reserve(unique.size());
    for (const viewport::ScreenInfo& screen : unique) {
        scenes.push_back(buildScene(viewports, regions, screen));
    }
    return scenes;
}

} // namespace motiva::workspace::ambient
