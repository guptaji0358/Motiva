#include "workspace/organization/SmartGroupManager.h"

#include <utility>

namespace motiva::workspace::organization {

const char* toString(GroupError error)
{
    switch (error) {
    case GroupError::None: return "none";
    case GroupError::UnknownGroup: return "unknown-group";
    case GroupError::UnknownMember: return "unknown-member";
    case GroupError::ItemAlreadyGrouped: return "item-already-grouped";
    case GroupError::InvalidItem: return "invalid-item";
    }
    return "unknown";
}

SmartGroup* SmartGroupManager::find(SmartGroupId id)
{
    auto it = groups_.find(id);
    return it == groups_.end() ? nullptr : &it->second;
}

const SmartGroup* SmartGroupManager::find(SmartGroupId id) const
{
    auto it = groups_.find(id);
    return it == groups_.end() ? nullptr : &it->second;
}

void SmartGroupManager::rebaseTo(SmartGroup& group, ItemId item)
{
    WorkspacePoint shift{};
    for (const SmartGroupMember& m : group.members) {
        if (m.item == item) {
            shift = m.offset;
            break;
        }
    }
    for (SmartGroupMember& m : group.members) {
        m.offset.x -= shift.x;
        m.offset.y -= shift.y;
    }
    group.anchor = item;
}

GroupResult SmartGroupManager::create(std::string name)
{
    SmartGroup group;
    group.id = nextId_++;
    group.name = std::move(name);

    GroupResult result;
    result.id = group.id;
    groups_.emplace(group.id, std::move(group));
    return result;
}

GroupResult SmartGroupManager::rename(SmartGroupId id, std::string name)
{
    GroupResult result;
    result.id = id;
    SmartGroup* group = find(id);
    if (group == nullptr) {
        result.error = GroupError::UnknownGroup;
        return result;
    }
    group->name = std::move(name);
    return result;
}

GroupResult SmartGroupManager::deleteGroup(SmartGroupId id)
{
    GroupResult result;
    result.id = id;
    auto it = groups_.find(id);
    if (it == groups_.end()) {
        result.error = GroupError::UnknownGroup;
        return result;
    }
    for (const SmartGroupMember& m : it->second.members) {
        membership_.erase(m.item);
    }
    groups_.erase(it);
    return result;
}

GroupResult SmartGroupManager::addMember(SmartGroupId id, ItemId item, WorkspacePoint offset)
{
    GroupResult result;
    result.id = id;
    SmartGroup* group = find(id);
    if (group == nullptr) {
        result.error = GroupError::UnknownGroup;
        return result;
    }
    if (item == 0) {
        result.error = GroupError::InvalidItem;
        return result;
    }
    if (membership_.count(item) != 0) {
        result.error = GroupError::ItemAlreadyGrouped;
        return result;
    }

    const bool becomesAnchor = group->members.empty();
    if (becomesAnchor) {
        offset = WorkspacePoint{};
    }
    group->members.push_back(SmartGroupMember{item, offset});
    membership_[item] = id;
    if (becomesAnchor) {
        group->anchor = item;
    }
    return result;
}

GroupResult SmartGroupManager::removeMember(SmartGroupId id, ItemId item)
{
    GroupResult result;
    result.id = id;
    SmartGroup* group = find(id);
    if (group == nullptr) {
        result.error = GroupError::UnknownGroup;
        return result;
    }

    auto pos = group->members.begin();
    while (pos != group->members.end() && pos->item != item) {
        ++pos;
    }
    if (pos == group->members.end()) {
        result.error = GroupError::UnknownMember;
        return result;
    }

    const bool wasAnchor = (item == group->anchor);
    group->members.erase(pos);
    membership_.erase(item);

    if (group->members.empty()) {
        group->anchor = 0;
    } else if (wasAnchor) {
        rebaseTo(*group, group->members.front().item);
    }
    return result;
}

GroupResult SmartGroupManager::setAnchor(SmartGroupId id, ItemId item)
{
    GroupResult result;
    result.id = id;
    SmartGroup* group = find(id);
    if (group == nullptr) {
        result.error = GroupError::UnknownGroup;
        return result;
    }

    bool isMember = false;
    for (const SmartGroupMember& m : group->members) {
        if (m.item == item) {
            isMember = true;
            break;
        }
    }
    if (!isMember) {
        result.error = GroupError::UnknownMember;
        return result;
    }

    rebaseTo(*group, item);
    return result;
}

std::optional<SmartGroup> SmartGroupManager::get(SmartGroupId id) const
{
    const SmartGroup* group = find(id);
    if (group == nullptr) {
        return std::nullopt;
    }
    return *group;
}

std::optional<SmartGroupId> SmartGroupManager::groupOf(ItemId item) const
{
    auto it = membership_.find(item);
    if (it == membership_.end()) {
        return std::nullopt;
    }
    return it->second;
}

GroupResolution SmartGroupManager::resolve(SmartGroupId id, WorkspacePoint anchorPosition,
                                           const KnownItemPredicate& isKnown) const
{
    GroupResolution resolution;
    const SmartGroup* group = find(id);
    if (group == nullptr) {
        resolution.error = GroupError::UnknownGroup;
        return resolution;
    }

    resolution.members.reserve(group->members.size());
    for (const SmartGroupMember& m : group->members) {
        ResolvedMember r;
        r.item = m.item;
        r.offset = m.offset;
        r.position = WorkspacePoint{anchorPosition.x + m.offset.x, anchorPosition.y + m.offset.y};
        r.present = !isKnown || isKnown(m.item);
        if (!r.present) {
            resolution.missing.push_back(m.item);
        }
        resolution.members.push_back(r);
    }
    return resolution;
}

std::vector<SmartGroup> SmartGroupManager::list() const
{
    std::vector<SmartGroup> out;
    out.reserve(groups_.size());
    for (const auto& entry : groups_) {
        out.push_back(entry.second);
    }
    return out;
}

} // namespace motiva::workspace::organization
