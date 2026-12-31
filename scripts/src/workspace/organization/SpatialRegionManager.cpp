#include "workspace/organization/SpatialRegionManager.h"

#include <algorithm>
#include <utility>

namespace motiva::workspace::organization {

const char* toString(RegionError error)
{
    switch (error) {
    case RegionError::None: return "none";
    case RegionError::UnknownId: return "unknown-id";
    case RegionError::LimitReached: return "limit-reached";
    case RegionError::InvalidRect: return "invalid-rect";
    }
    return "unknown";
}

bool SpatialRegionManager::hasPositiveArea(const WorkspaceBounds& rect)
{
    return rect.maxX > rect.minX && rect.maxY > rect.minY;
}

bool SpatialRegionManager::overlaps(const WorkspaceBounds& a, const WorkspaceBounds& b)
{
    if (!hasPositiveArea(a) || !hasPositiveArea(b)) {
        return false;
    }
    return a.minX < b.maxX && b.minX < a.maxX && a.minY < b.maxY && b.minY < a.maxY;
}

bool SpatialRegionManager::contains(const WorkspaceBounds& rect, WorkspacePoint point)
{
    return point.x >= rect.minX && point.x < rect.maxX && point.y >= rect.minY && point.y < rect.maxY;
}

RegionResult SpatialRegionManager::create(std::string label, WorkspaceBounds bounds)
{
    RegionResult result;
    if (regions_.size() >= kMaxRegions) {
        result.error = RegionError::LimitReached;
        return result;
    }
    if (!hasPositiveArea(bounds)) {
        result.error = RegionError::InvalidRect;
        return result;
    }

    SpatialRegion region;
    region.id = nextId_++;
    region.label = std::move(label);
    region.bounds = bounds;

    result.id = region.id;
    result.overlaps = overlapsExcluding(region.id, bounds);
    regions_.push_back(std::move(region));
    return result;
}

std::optional<SpatialRegion> SpatialRegionManager::get(RegionId id) const
{
    const SpatialRegion* region = find(id);
    if (region == nullptr) {
        return std::nullopt;
    }
    return *region;
}

RegionResult SpatialRegionManager::move(RegionId id, WorkspacePoint topLeft)
{
    RegionResult result;
    result.id = id;
    SpatialRegion* region = find(id);
    if (region == nullptr) {
        result.error = RegionError::UnknownId;
        return result;
    }

    const int width = region->bounds.maxX - region->bounds.minX;
    const int height = region->bounds.maxY - region->bounds.minY;
    WorkspaceBounds moved{topLeft.x, topLeft.y, topLeft.x + width, topLeft.y + height};

    region->bounds = moved;
    result.overlaps = overlapsExcluding(id, moved);
    return result;
}

RegionResult SpatialRegionManager::resize(RegionId id, int width, int height)
{
    RegionResult result;
    result.id = id;
    SpatialRegion* region = find(id);
    if (region == nullptr) {
        result.error = RegionError::UnknownId;
        return result;
    }
    if (width <= 0 || height <= 0) {
        result.error = RegionError::InvalidRect;
        return result;
    }

    WorkspaceBounds resized{region->bounds.minX, region->bounds.minY,
                            region->bounds.minX + width, region->bounds.minY + height};

    region->bounds = resized;
    result.overlaps = overlapsExcluding(id, resized);
    return result;
}

RegionResult SpatialRegionManager::remove(RegionId id)
{
    RegionResult result;
    result.id = id;
    const auto it = std::find_if(regions_.begin(), regions_.end(),
                                 [id](const SpatialRegion& r) { return r.id == id; });
    if (it == regions_.end()) {
        result.error = RegionError::UnknownId;
        return result;
    }
    regions_.erase(it);
    return result;
}

std::vector<RegionId> SpatialRegionManager::overlapsExcluding(RegionId id,
                                                             const WorkspaceBounds& bounds) const
{
    std::vector<RegionId> ids;
    for (const SpatialRegion& other : regions_) {
        if (other.id != id && overlaps(other.bounds, bounds)) {
            ids.push_back(other.id);
        }
    }
    return ids;
}

SpatialRegion* SpatialRegionManager::find(RegionId id)
{
    const auto it = std::find_if(regions_.begin(), regions_.end(),
                                 [id](const SpatialRegion& r) { return r.id == id; });
    return it == regions_.end() ? nullptr : &*it;
}

const SpatialRegion* SpatialRegionManager::find(RegionId id) const
{
    const auto it = std::find_if(regions_.begin(), regions_.end(),
                                 [id](const SpatialRegion& r) { return r.id == id; });
    return it == regions_.end() ? nullptr : &*it;
}

} // namespace motiva::workspace::organization
