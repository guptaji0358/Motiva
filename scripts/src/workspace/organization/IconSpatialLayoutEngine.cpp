// M04-T02: pure target placement. See IconSpatialLayoutEngine.h for the rules. No Qt GUI, no Win32.

#include "workspace/organization/IconSpatialLayoutEngine.h"

namespace motiva::workspace::organization {

namespace {

// Square spiral directions: right, down, left, up.
constexpr int kDx[4] = {1, 0, -1, 0};
constexpr int kDy[4] = {0, 1, 0, -1};

bool isOccupied(WorkspacePoint p, const std::vector<WorkspacePoint>& occupied)
{
    for (const WorkspacePoint& o : occupied) {
        if (o == p) return true;
    }
    return false;
}

} // namespace

IconSpatialLayoutEngine::IconSpatialLayoutEngine(IconLayoutConfig config)
    : config_(config), snap_(config.snap)
{
}

WorkspacePoint IconSpatialLayoutEngine::clampToVisible(WorkspacePoint point) const
{
    if (!config_.visible.isValid()) return point;
    return config_.visible.clamp(point);
}

PlacementResult IconSpatialLayoutEngine::place(WorkspacePoint desired,
                                               const std::vector<WorkspacePoint>& occupied) const
{
    if (!config_.visible.isValid()) {
        return PlacementResult{desired, false, 0};
    }

    // Each occupied position acts as a 1x1 neighbour, so neighbour alignment can pull the start
    // cell onto its lines (within tolerance).
    std::vector<NeighbourRect> neighbours;
    neighbours.reserve(occupied.size());
    for (const WorkspacePoint& o : occupied) {
        neighbours.push_back(NeighbourRect{o.x, o.y, o.x, o.y});
    }

    const WorkspacePoint start = clampToVisible(snap_.snap(desired, neighbours));
    if (!isOccupied(start, occupied)) {
        return PlacementResult{start, true, 0};
    }

    const int cell = config_.snap.gridStep > 0 ? config_.snap.gridStep : 1;
    int dx = 0;
    int dy = 0;
    int step = 0;
    // Leg lengths 1,1,2,2,3,3,...; leg index selects the direction (legs % 4).
    for (int legs = 0; step < kMaxSpiralSteps; ++legs) {
        const int legLength = legs / 2 + 1;
        const int dir = legs % 4;
        for (int i = 0; i < legLength && step < kMaxSpiralSteps; ++i) {
            dx += kDx[dir];
            dy += kDy[dir];
            ++step;
            const WorkspacePoint raw{start.x + dx * cell, start.y + dy * cell};
            const WorkspacePoint candidate = clampToVisible(snap_.snapToGrid(raw));
            if (!isOccupied(candidate, occupied)) {
                return PlacementResult{candidate, true, step};
            }
        }
    }

    // No free cell within kMaxSpiralSteps: documented failure with the clamped start cell.
    return PlacementResult{start, false, kMaxSpiralSteps};
}

} // namespace motiva::workspace::organization
