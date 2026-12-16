// M04-T01: pure snapping. See SnapEngine.h for the rules. No Qt, no Win32.

#include "workspace/organization/SnapEngine.h"

#include <cstdint>
#include <cstdlib>

namespace motiva::workspace::organization {

namespace {

// Floor division for a positive divisor (correct for negative numerators).
std::int64_t floorDiv(std::int64_t a, std::int64_t b)
{
    std::int64_t q = a / b;
    if ((a % b != 0) && (a < 0)) --q;
    return q;
}

// Clamp a configured tolerance: negative means exact matches only.
int effectiveTolerance(int tolerance)
{
    return tolerance < 0 ? 0 : tolerance;
}

// Nearest alignment line on one axis within tolerance. `candidate` is returned unchanged
// when no line qualifies. Lines are visited in order (neighbour, low, centre, high) and a
// strictly smaller distance is required to replace the current best, so ties keep the first.
int snapAxis(int candidate, const std::vector<NeighbourRect>& neighbours, bool xAxis, int tolerance)
{
    int best = candidate;
    int bestDist = -1;
    for (const NeighbourRect& n : neighbours) {
        const int lo = xAxis ? n.minX : n.minY;
        const int hi = xAxis ? n.maxX : n.maxY;
        const int mid = lo + (hi - lo) / 2;
        const int lines[3] = {lo, mid, hi};
        for (int line : lines) {
            const int dist = std::abs(candidate - line);
            if (dist > tolerance) continue;
            if (bestDist < 0 || dist < bestDist) {
                bestDist = dist;
                best = line;
            }
        }
    }
    return best;
}

} // namespace

int SnapEngine::roundToGrid(int value, int gridStep)
{
    if (gridStep <= 0) return value;
    // n = round(value / step), ties toward +infinity: floor((2v + step) / (2 step)).
    const std::int64_t v = value;
    const std::int64_t s = gridStep;
    const std::int64_t n = floorDiv(2 * v + s, 2 * s);
    return static_cast<int>(n * s);
}

bool SnapEngine::withinTolerance(int candidate, int target, int tolerance)
{
    const std::int64_t diff = static_cast<std::int64_t>(candidate) - target;
    const std::int64_t absDiff = diff < 0 ? -diff : diff;
    return absDiff <= effectiveTolerance(tolerance);
}

WorkspacePoint SnapEngine::snapToGrid(WorkspacePoint point) const
{
    point.x = roundToGrid(point.x, config_.gridStep);
    point.y = roundToGrid(point.y, config_.gridStep);
    return point;
}

WorkspacePoint SnapEngine::snapToNeighbours(WorkspacePoint point,
                                            const std::vector<NeighbourRect>& neighbours) const
{
    const int tol = effectiveTolerance(config_.tolerance);
    point.x = snapAxis(point.x, neighbours, true, tol);
    point.y = snapAxis(point.y, neighbours, false, tol);
    return point;
}

WorkspacePoint SnapEngine::snap(WorkspacePoint point,
                                const std::vector<NeighbourRect>& neighbours) const
{
    return snapToNeighbours(snapToGrid(point), neighbours);
}

} // namespace motiva::workspace::organization
