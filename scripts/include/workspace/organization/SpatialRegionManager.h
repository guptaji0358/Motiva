#pragma once

// M04-T03: pure CRUD for visual regions (rectangles in workspace units). Pure C++: no Qt, no
// Win32, no shell writes. Regions are metadata only; M05 draws them.
//
// Geometry rule (half-open): a region with bounds (minX, minY, maxX, maxY) covers the workspace
// units x in [minX, maxX) and y in [minY, maxY). Width is maxX - minX, height is maxY - minY, and
// both must be greater than 0. Two regions OVERLAP only when their open interiors intersect:
//   overlap  <=>  a.minX < b.maxX && b.minX < a.maxX && a.minY < b.maxY && b.minY < a.maxY
// So regions whose edges merely touch (a.maxX == b.minX, or a.maxY == b.minY) do NOT overlap.
// Note: this differs from the inclusive reading of WorkspaceBounds elsewhere; here the bounds
// are interpreted as half-open for regions only.
//
// Overlap policy: create and move/resize never refuse because of overlap. They succeed and return
// the ids of the existing regions that overlap the new geometry (a warning), so the caller can
// decide what to do.
//
// Limit: at most kMaxRegions (200) regions exist at once. Creating the 201st region is refused
// with RegionError::LimitReached and nothing is stored. Deleting a region frees a slot.
//
// Ids: each created region gets a new id starting at 1 and increasing. Ids are never reused,
// even after delete, so a stale id can never silently refer to a different region.
//
// Unknown ids: update and delete with an id that does not exist return RegionError::UnknownId
// and change nothing. Read with an unknown id returns std::nullopt.

#include "workspace/Types.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace motiva::workspace::organization {

using RegionId = std::uint64_t;

// Documented maximum number of regions held at once.
inline constexpr std::size_t kMaxRegions = 200;

enum class RegionError {
    None,
    UnknownId,     // update or delete of an id that does not exist
    LimitReached,  // create refused: kMaxRegions regions already exist
    InvalidRect,   // width or height is not greater than 0
};

// Text for logs and tests. Stable strings, not user-facing copy.
const char* toString(RegionError error);

struct SpatialRegion {
    RegionId id = 0;
    std::string label;
    WorkspaceBounds bounds{};  // half-open rectangle, see header rule
};

// Result of create, move, resize. `overlaps` lists the ids of other regions that overlap the
// region's new geometry. It is a warning only: a non-empty list does not make error != None.
struct RegionResult {
    RegionError error = RegionError::None;
    RegionId id = 0;
    std::vector<RegionId> overlaps;

    bool ok() const { return error == RegionError::None; }
};

class SpatialRegionManager {
public:
    SpatialRegionManager() = default;

    // Half-open overlap test, the rule above. Zero-area rectangles never overlap anything.
    static bool overlaps(const WorkspaceBounds& a, const WorkspaceBounds& b);

    // Half-open point test (conflict rule O-T06-3): the left and top edges are inside, the right
    // and bottom edges are not. A zero-area rectangle contains nothing.
    static bool contains(const WorkspaceBounds& rect, WorkspacePoint point);

    // True when width and height are both greater than 0.
    static bool hasPositiveArea(const WorkspaceBounds& rect);

    // Create. Refused (LimitReached) when size() == kMaxRegions; InvalidRect when zero area.
    RegionResult create(std::string label, WorkspaceBounds bounds);

    // Read. Returns std::nullopt for an unknown id.
    std::optional<SpatialRegion> get(RegionId id) const;

    // All regions in creation order (ascending id).
    const std::vector<SpatialRegion>& list() const { return regions_; }

    // Move the region's top-left corner to `topLeft`, keeping its width and height.
    RegionResult move(RegionId id, WorkspacePoint topLeft);

    // Resize, keeping the top-left corner. Width and height must be greater than 0.
    RegionResult resize(RegionId id, int width, int height);

    // Delete. UnknownId when the id does not exist. Ok result has no overlaps.
    RegionResult remove(RegionId id);

    std::size_t size() const { return regions_.size(); }

private:
    // Ids of other regions (not `id`) that overlap `bounds`, in creation order.
    std::vector<RegionId> overlapsExcluding(RegionId id, const WorkspaceBounds& bounds) const;

    SpatialRegion* find(RegionId id);
    const SpatialRegion* find(RegionId id) const;

    std::vector<SpatialRegion> regions_;
    RegionId nextId_ = 1;
};

} // namespace motiva::workspace::organization
