#pragma once

// M04-T01: pure snapping for free icon placement. Grid rounding, tolerance-based snapping to
// neighbour alignment lines. Pure C++: no Qt, no Win32, no shell writes.
//
// Tolerance rule (inclusive): a candidate coordinate snaps to a target when the absolute
// difference |candidate - target| is less than or equal to `tolerance`. A difference of exactly
// `tolerance` snaps; a difference of `tolerance + 1` does not. A negative tolerance is treated
// as 0 (only exact matches snap).
//
// Grid rule: a coordinate rounds to the nearest multiple of `gridStep`. Exact half-steps round
// toward +infinity (so 5 with step 10 gives 10, and -5 with step 10 gives 0). A non-positive
// `gridStep` disables grid rounding (the point is returned unchanged).
//
// Neighbour rule: each axis is considered separately. For every neighbour rectangle the engine
// offers three alignment lines per axis: its low edge, its centre and its high edge. The
// candidate snaps on that axis to the closest line whose distance is within tolerance. Ties on
// distance are broken by the first neighbour in the input order, then low edge, centre, high edge.
// When no line is within tolerance, that axis keeps the candidate value (or its grid-rounded value
// when grid snapping is enabled and applied first). Neighbour snapping runs after grid rounding.
//
// Coordinates are WorkspacePoint / WorkspaceBounds units (the integer workspace grid).

#include "workspace/Types.h"

#include <vector>

namespace motiva::workspace::organization {

// A neighbour's occupied rectangle, in workspace units. Inclusive edges, as WorkspaceBounds.
using NeighbourRect = WorkspaceBounds;

struct SnapConfig {
    int gridStep = 0;   // <= 0 disables grid rounding
    int tolerance = 0;  // inclusive; negative is treated as 0
};

class SnapEngine {
public:
    SnapEngine() = default;
    explicit SnapEngine(SnapConfig config) : config_(config) {}

    const SnapConfig& config() const { return config_; }

    // Rounds one coordinate to the nearest multiple of gridStep (ties toward +infinity).
    // Returns the value unchanged when gridStep <= 0.
    static int roundToGrid(int value, int gridStep);

    // True when |candidate - target| <= tolerance (inclusive rule above).
    static bool withinTolerance(int candidate, int target, int tolerance);

    // Grid rounding only, both axes.
    WorkspacePoint snapToGrid(WorkspacePoint point) const;

    // Neighbour alignment only, both axes, using the tolerance rule. Grid rounding is not applied.
    WorkspacePoint snapToNeighbours(WorkspacePoint point,
                                    const std::vector<NeighbourRect>& neighbours) const;

    // Grid rounding first, then neighbour alignment on the grid-rounded point.
    WorkspacePoint snap(WorkspacePoint point,
                        const std::vector<NeighbourRect>& neighbours) const;

private:
    SnapConfig config_{};
};

} // namespace motiva::workspace::organization
