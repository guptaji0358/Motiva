#pragma once

#include "workspace/CoordinateEngine.h"
#include "workspace/Types.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace motiva::workspace {

// In-memory model of the Living Workspace (M02-T02). Pure C++ (D-007): no Qt, Win32 or COM.
//
// Rules:
//  - Every position written to the model is clamped to the configured bounds first (D-011, R-11).
//    Out-of-bounds input is never stored.
//  - Item ids are unique, non-zero and never reused within one model instance.
//  - Regions are a placeholder (id + name + rectangle). Their behaviour belongs to M04.
//  - The model does not notify anyone. WorkspaceStateManager owns change signalling.

using ItemId = std::uint64_t;
using RegionId = std::uint64_t;

struct WorkspaceItem {
    ItemId id = 0;
    std::string key;            // caller-defined identity (e.g. normalised shell key); may be empty
    WorkspacePoint position{};  // always inside the configured bounds
};

// Placeholder for M04 regions: a named, inclusive workspace rectangle.
struct WorkspaceRegion {
    RegionId id = 0;
    std::string name;
    WorkspaceBounds area{};
};

enum class ModelError {
    None,
    InvalidConfig,     // reserved: the engine sanitises, so the model itself never reports this
    UnknownItem,
    UnknownRegion,
    DuplicateItemKey,  // a non-empty key is already used by another item
    InvalidRegion      // region area is not a valid rectangle
};

const char* toString(ModelError e);

class WorkspaceModel {
public:
    explicit WorkspaceModel(const WorkspaceConfig& config = {});

    const CoordinateEngine& engine() const { return m_engine; }
    bool wasConfigSanitised() const { return m_engine.wasSanitised(); }

    // Items. addItem clamps the position and returns the new id via outId.
    ModelError addItem(const std::string& key, WorkspacePoint position, ItemId& outId);
    ModelError removeItem(ItemId id);
    // Moves an item. The stored position is the clamped value; outPosition reports it.
    ModelError moveItem(ItemId id, WorkspacePoint position, WorkspacePoint* outPosition = nullptr);

    bool hasItem(ItemId id) const { return m_items.count(id) != 0; }
    const WorkspaceItem* item(ItemId id) const;
    std::vector<WorkspaceItem> items() const;  // ordered by id
    std::size_t itemCount() const { return m_items.size(); }

    // Regions (placeholder).
    ModelError addRegion(const std::string& name, WorkspaceBounds area, RegionId& outId);
    ModelError removeRegion(RegionId id);
    bool hasRegion(RegionId id) const { return m_regions.count(id) != 0; }
    const WorkspaceRegion* region(RegionId id) const;
    std::vector<WorkspaceRegion> regions() const;  // ordered by id
    std::size_t regionCount() const { return m_regions.size(); }

private:
    CoordinateEngine m_engine;
    std::map<ItemId, WorkspaceItem> m_items;
    std::map<RegionId, WorkspaceRegion> m_regions;
    ItemId m_nextItemId = 1;
    RegionId m_nextRegionId = 1;
};

} // namespace motiva::workspace
