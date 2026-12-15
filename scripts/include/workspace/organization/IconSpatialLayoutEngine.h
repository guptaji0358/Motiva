#pragma once

// M04-T02: pure target placement for free icons. Given a desired workspace position and the
// positions already occupied, returns a deterministic target: snapped with SnapEngine, then a
// bounded square-spiral search for a free cell, then clamped to the visible workspace rectangle.
// Pure C++: no Qt GUI, no Win32, no shell writes.
//
// Rules:
// - Start cell: SnapEngine::snap (grid rounding, then neighbour alignment against the occupied
//   positions, each treated as a 1x1 neighbour rectangle), then clamped to the visible bounds.
// - Spiral: step 0 is the start cell. Steps 1..kMaxSpiralSteps (64) follow a square spiral
//   (right, down, left, up, with leg lengths 1,1,2,2,3,3,...). Each step moves by one cell,
//   where a cell is `gridStep` (or 1 when gridStep <= 0). Each candidate is grid-rounded and
//   clamped to the visible bounds before the free check.
// - A candidate is free when no occupied position equals it exactly.
// - The first free candidate wins (found = true, steps = its spiral index). When none is free
//   within 64 steps the search stops and returns found = false, steps = 64, and the clamped
//   start cell as a documented fallback. The caller must treat found = false as "no free cell".
// - Deterministic: identical inputs always produce identical results.
//
// Coordinates are WorkspacePoint / WorkspaceBounds units.

#include "workspace/Types.h"
#include "workspace/organization/SnapEngine.h"

#include <vector>

namespace motiva::workspace::organization {

struct IconLayoutConfig {
    WorkspaceBounds visible{};  // allowed workspace rectangle; every target is clamped here
    SnapConfig snap{};          // grid step (also the spiral cell size) and neighbour tolerance
};

struct PlacementResult {
    WorkspacePoint position{};  // always inside the visible bounds
    bool found = false;         // true: a free cell was found within the step limit
    int steps = 0;              // spiral index of the chosen cell (0 = start cell)
};

class IconSpatialLayoutEngine {
public:
    static constexpr int kMaxSpiralSteps = 64;

    IconSpatialLayoutEngine() = default;
    explicit IconSpatialLayoutEngine(IconLayoutConfig config);

    const IconLayoutConfig& config() const { return config_; }

    // Clamps a point to the visible rectangle. Returns the point unchanged when the bounds are
    // invalid (max < min); see place() for how that case is reported.
    WorkspacePoint clampToVisible(WorkspacePoint point) const;

    // Target for an icon wanting `desired`, avoiding exact matches in `occupied`.
    // With invalid visible bounds, returns { desired, found = false, steps = 0 }.
    PlacementResult place(WorkspacePoint desired, const std::vector<WorkspacePoint>& occupied) const;

private:
    IconLayoutConfig config_{};
    SnapEngine snap_{};
};

} // namespace motiva::workspace::organization
