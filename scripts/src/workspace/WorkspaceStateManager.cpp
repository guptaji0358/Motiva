#include "workspace/WorkspaceStateManager.h"

#include <algorithm>

namespace motiva::workspace {

WorkspaceStateManager::WorkspaceStateManager(const WorkspaceConfig& config)
    : m_model(config)
{
}

WorkspaceStateManager::ListenerId WorkspaceStateManager::subscribe(Listener listener)
{
    const ListenerId id = m_nextListenerId++;
    m_listeners.emplace_back(id, std::move(listener));
    return id;
}

void WorkspaceStateManager::unsubscribe(ListenerId id)
{
    m_listeners.erase(
        std::remove_if(m_listeners.begin(), m_listeners.end(),
                       [id](const auto& entry) { return entry.first == id; }),
        m_listeners.end());
}

void WorkspaceStateManager::emit(const WorkspaceChange& change)
{
    // Copy so a listener that unsubscribes during the call does not invalidate iteration.
    const auto listeners = m_listeners;
    for (const auto& entry : listeners) {
        if (entry.second) {
            entry.second(change);
        }
    }
}

ModelError WorkspaceStateManager::addItem(const std::string& key, WorkspacePoint position, ItemId& outId)
{
    const ModelError err = m_model.addItem(key, position, outId);
    if (err != ModelError::None) {
        return err;
    }
    WorkspaceChange change;
    change.kind = ChangeKind::ItemAdded;
    change.itemId = outId;
    change.to = m_model.item(outId)->position;
    emit(change);
    return ModelError::None;
}

ModelError WorkspaceStateManager::removeItem(ItemId id)
{
    const ModelError err = m_model.removeItem(id);
    if (err != ModelError::None) {
        return err;
    }
    WorkspaceChange change;
    change.kind = ChangeKind::ItemRemoved;
    change.itemId = id;
    emit(change);
    return ModelError::None;
}

ModelError WorkspaceStateManager::moveItem(ItemId id, WorkspacePoint position, WorkspacePoint* outPosition)
{
    const WorkspaceItem* before = m_model.item(id);
    if (!before) {
        return ModelError::UnknownItem;
    }
    const WorkspacePoint from = before->position;

    WorkspacePoint to{};
    const ModelError err = m_model.moveItem(id, position, &to);
    if (err != ModelError::None) {
        return err;
    }
    if (outPosition) {
        *outPosition = to;
    }
    WorkspaceChange change;
    change.kind = ChangeKind::ItemMoved;
    change.itemId = id;
    change.from = from;
    change.to = to;
    emit(change);
    return ModelError::None;
}

ModelError WorkspaceStateManager::addRegion(const std::string& name, WorkspaceBounds area, RegionId& outId)
{
    const ModelError err = m_model.addRegion(name, area, outId);
    if (err != ModelError::None) {
        return err;
    }
    WorkspaceChange change;
    change.kind = ChangeKind::RegionAdded;
    change.regionId = outId;
    emit(change);
    return ModelError::None;
}

ModelError WorkspaceStateManager::removeRegion(RegionId id)
{
    const ModelError err = m_model.removeRegion(id);
    if (err != ModelError::None) {
        return err;
    }
    WorkspaceChange change;
    change.kind = ChangeKind::RegionRemoved;
    change.regionId = id;
    emit(change);
    return ModelError::None;
}

} // namespace motiva::workspace
