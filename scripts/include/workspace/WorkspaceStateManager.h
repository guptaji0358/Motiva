#pragma once

#include "workspace/WorkspaceModel.h"

#include <functional>
#include <string>
#include <vector>

namespace motiva::workspace {

// Kind of change reported after a successful mutation.
enum class ChangeKind {
    ItemAdded,
    ItemRemoved,
    ItemMoved,
    RegionAdded,
    RegionRemoved
};

// Change notification. Only successful mutations emit one. Failed calls emit nothing.
struct WorkspaceChange {
    ChangeKind kind = ChangeKind::ItemAdded;
    ItemId itemId = 0;       // set for item changes
    RegionId regionId = 0;   // set for region changes
    WorkspacePoint from{};   // previous position (ItemMoved only)
    WorkspacePoint to{};     // new position (ItemAdded, ItemMoved)
};

// Owns a WorkspaceModel and is the only mutation entry point for callers (M02-T02).
// Pure C++ (D-007). Subscribers are plain callbacks, invoked synchronously after the
// model has changed. A subscriber must not mutate the manager from inside its callback.
class WorkspaceStateManager {
public:
    using Listener = std::function<void(const WorkspaceChange&)>;
    using ListenerId = std::size_t;

    explicit WorkspaceStateManager(const WorkspaceConfig& config = {});

    // Returns an id for later unsubscribe. Listeners are called in subscription order.
    ListenerId subscribe(Listener listener);
    void unsubscribe(ListenerId id);

    ModelError addItem(const std::string& key, WorkspacePoint position, ItemId& outId);
    ModelError removeItem(ItemId id);
    ModelError moveItem(ItemId id, WorkspacePoint position, WorkspacePoint* outPosition = nullptr);

    ModelError addRegion(const std::string& name, WorkspaceBounds area, RegionId& outId);
    ModelError removeRegion(RegionId id);

    // Read access, no mutation.
    const WorkspaceModel& model() const { return m_model; }

private:
    void emit(const WorkspaceChange& change);

    WorkspaceModel m_model;
    std::vector<std::pair<ListenerId, Listener>> m_listeners;
    ListenerId m_nextListenerId = 1;
};

} // namespace motiva::workspace
