#pragma once

// M04-T04: pure smart-group manager. Pure C++: no Qt GUI, no Win32, no shell writes. Groups are
// metadata only; the caller applies any movement through the single position controller.
//
// Rules:
//  - Membership is one group per item. An item already in a group is refused by a second add with
//    GroupError::ItemAlreadyGrouped and nothing changes. groupOf(item) answers which group holds it.
//  - Each group has an anchor item (one of its members) and an offset for every member, measured in
//    workspace units from the anchor. The anchor's own offset is always (0, 0).
//  - The first member added to an empty group becomes its anchor; its offset is forced to (0, 0).
//  - setAnchor(item) makes another member the anchor. Offsets are re-based so every member keeps its
//    position relative to the old anchor; the new anchor gets (0, 0).
//  - removeMember of the anchor promotes the earliest remaining member (insertion order) to anchor,
//    re-basing offsets the same way. Removing the last member leaves an empty group with anchor 0.
//  - deleteGroup releases all its members: each one can then join another group. Items themselves are
//    not touched, so deleting a group never removes an item from the workspace.
//  - Ids (groups and items) must be non-zero. A zero item id is refused with InvalidItem.
//
// Partial state: resolve(group, anchorPosition, isKnown) returns EVERY member, in insertion order.
// A member the workspace does not know (removed from the shell, or never added to the workspace) is
// flagged present == false and listed in `missing`. It is never dropped. Its position is still
// computed (anchorPosition + offset) so the caller can show or retry it. resolve does not clamp
// positions; clamping to workspace bounds is the caller's job.
//
// Ids: each created group gets a new id starting at 1 and increasing. Ids are never reused.
//
// Unknown ids: operations on a group id that does not exist return GroupError::UnknownGroup and
// change nothing. Reads with an unknown group id return std::nullopt (or an empty resolution with
// UnknownGroup).

#include "workspace/Types.h"
#include "workspace/WorkspaceModel.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace motiva::workspace::organization {

using SmartGroupId = std::uint64_t;

enum class GroupError {
    None,
    UnknownGroup,       // operation on a group id that does not exist
    UnknownMember,      // remove or setAnchor of an item that is not a member of the group
    ItemAlreadyGrouped, // add of an item that already belongs to a group (one group per item)
    InvalidItem,        // item id 0
};

// Text for logs and tests. Stable strings, not user-facing copy.
const char* toString(GroupError error);

struct SmartGroupMember {
    ItemId item = 0;
    WorkspacePoint offset{};  // workspace units from the anchor; (0, 0) for the anchor
};

struct SmartGroup {
    SmartGroupId id = 0;
    std::string name;
    ItemId anchor = 0;                       // 0 only when the group has no members
    std::vector<SmartGroupMember> members;   // insertion order; the anchor is one of them
};

struct GroupResult {
    GroupError error = GroupError::None;
    SmartGroupId id = 0;

    bool ok() const { return error == GroupError::None; }
};

struct ResolvedMember {
    ItemId item = 0;
    WorkspacePoint offset{};
    WorkspacePoint position{};  // anchorPosition + offset (not clamped)
    bool present = false;       // false when the workspace does not know this item
};

// Result of resolve. `members` holds every member, in insertion order. `missing` lists the ids of
// members with present == false, in the same order. partial() is true when `missing` is not empty.
struct GroupResolution {
    GroupError error = GroupError::None;
    std::vector<ResolvedMember> members;
    std::vector<ItemId> missing;

    bool ok() const { return error == GroupError::None; }
    bool partial() const { return !missing.empty(); }
};

// Answers whether the workspace currently knows an item (for example, it is still on the shell).
using KnownItemPredicate = std::function<bool(ItemId)>;

class SmartGroupManager {
public:
    SmartGroupManager() = default;

    // Create an empty group. Always succeeds; returns the new id in `id`.
    GroupResult create(std::string name);

    // Rename. UnknownGroup when the id does not exist.
    GroupResult rename(SmartGroupId id, std::string name);

    // Delete the group and release all its members. UnknownGroup when the id does not exist.
    GroupResult deleteGroup(SmartGroupId id);

    // Add `item` at `offset` from the anchor. The first member of an empty group becomes the anchor
    // and its offset is forced to (0, 0). Refused: UnknownGroup, InvalidItem (item 0),
    // ItemAlreadyGrouped (item is in any group, including this one).
    GroupResult addMember(SmartGroupId id, ItemId item, WorkspacePoint offset);

    // Remove `item`. Refused: UnknownGroup, UnknownMember (not in this group). Removing the anchor
    // promotes the earliest remaining member (see header rules).
    GroupResult removeMember(SmartGroupId id, ItemId item);

    // Make `item` the anchor and re-base offsets. Refused: UnknownGroup, UnknownMember.
    GroupResult setAnchor(SmartGroupId id, ItemId item);

    // Read a group. std::nullopt for an unknown id.
    std::optional<SmartGroup> get(SmartGroupId id) const;

    // Group that holds `item`, or std::nullopt when the item is not in any group.
    std::optional<SmartGroupId> groupOf(ItemId item) const;

    // Resolve every member's position given the anchor's current position. Members the predicate
    // reports as unknown are flagged and listed in `missing`. With a null `isKnown`, every member is
    // treated as present. UnknownGroup (with no members) when the id does not exist.
    GroupResolution resolve(SmartGroupId id, WorkspacePoint anchorPosition,
                            const KnownItemPredicate& isKnown) const;

    // All groups in creation order (ascending id).
    std::vector<SmartGroup> list() const;

    std::size_t size() const { return groups_.size(); }

private:
    // Makes `item` the anchor of `group`, subtracting its offset from every member.
    static void rebaseTo(SmartGroup& group, ItemId item);

    SmartGroup* find(SmartGroupId id);
    const SmartGroup* find(SmartGroupId id) const;

    std::map<SmartGroupId, SmartGroup> groups_;
    std::map<ItemId, SmartGroupId> membership_;  // item -> the one group that holds it
    SmartGroupId nextId_ = 1;
};

} // namespace motiva::workspace::organization
