#include "workspace/WorkspaceModel.h"

namespace motiva::workspace {

const char* toString(ModelError e)
{
    switch (e) {
    case ModelError::None: return "None";
    case ModelError::InvalidConfig: return "InvalidConfig";
    case ModelError::UnknownItem: return "UnknownItem";
    case ModelError::UnknownRegion: return "UnknownRegion";
    case ModelError::DuplicateItemKey: return "DuplicateItemKey";
    case ModelError::InvalidRegion: return "InvalidRegion";
    }
    return "Unknown";
}

WorkspaceModel::WorkspaceModel(const WorkspaceConfig& config)
    : m_engine(config)
{
}

ModelError WorkspaceModel::addItem(const std::string& key, WorkspacePoint position, ItemId& outId)
{
    if (!key.empty()) {
        for (const auto& [id, existing] : m_items) {
            if (existing.key == key) {
                return ModelError::DuplicateItemKey;
            }
        }
    }

    WorkspaceItem item;
    item.id = m_nextItemId++;
    item.key = key;
    item.position = m_engine.clampToBounds(position);
    m_items.emplace(item.id, item);
    outId = item.id;
    return ModelError::None;
}

ModelError WorkspaceModel::removeItem(ItemId id)
{
    if (m_items.erase(id) == 0) {
        return ModelError::UnknownItem;
    }
    return ModelError::None;
}

ModelError WorkspaceModel::moveItem(ItemId id, WorkspacePoint position, WorkspacePoint* outPosition)
{
    auto it = m_items.find(id);
    if (it == m_items.end()) {
        return ModelError::UnknownItem;
    }
    it->second.position = m_engine.clampToBounds(position);
    if (outPosition) {
        *outPosition = it->second.position;
    }
    return ModelError::None;
}

const WorkspaceItem* WorkspaceModel::item(ItemId id) const
{
    auto it = m_items.find(id);
    return it == m_items.end() ? nullptr : &it->second;
}

std::vector<WorkspaceItem> WorkspaceModel::items() const
{
    std::vector<WorkspaceItem> out;
    out.reserve(m_items.size());
    for (const auto& [id, item] : m_items) {
        out.push_back(item);
    }
    return out;
}

ModelError WorkspaceModel::addRegion(const std::string& name, WorkspaceBounds area, RegionId& outId)
{
    if (!area.isValid()) {
        return ModelError::InvalidRegion;
    }

    // Clamping both corners keeps min <= max, so a valid input stays valid.
    WorkspaceRegion region;
    region.id = m_nextRegionId++;
    region.name = name;
    const WorkspacePoint lo = m_engine.clampToBounds(WorkspacePoint{area.minX, area.minY});
    const WorkspacePoint hi = m_engine.clampToBounds(WorkspacePoint{area.maxX, area.maxY});
    region.area = WorkspaceBounds{lo.x, lo.y, hi.x, hi.y};
    m_regions.emplace(region.id, region);
    outId = region.id;
    return ModelError::None;
}

ModelError WorkspaceModel::removeRegion(RegionId id)
{
    if (m_regions.erase(id) == 0) {
        return ModelError::UnknownRegion;
    }
    return ModelError::None;
}

const WorkspaceRegion* WorkspaceModel::region(RegionId id) const
{
    auto it = m_regions.find(id);
    return it == m_regions.end() ? nullptr : &it->second;
}

std::vector<WorkspaceRegion> WorkspaceModel::regions() const
{
    std::vector<WorkspaceRegion> out;
    out.reserve(m_regions.size());
    for (const auto& [id, region] : m_regions) {
        out.push_back(region);
    }
    return out;
}

} // namespace motiva::workspace
