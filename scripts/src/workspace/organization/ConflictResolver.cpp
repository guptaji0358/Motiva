#include "workspace/organization/ConflictResolver.h"

#include <algorithm>
#include <unordered_map>

namespace motiva::workspace::organization {

const char* toString(Resolution resolution)
{
    switch (resolution) {
    case Resolution::Unchanged: return "unchanged";
    case Resolution::Kept: return "kept";
    case Resolution::Relocated: return "relocated";
    case Resolution::Unplaceable: return "unplaceable";
    case Resolution::Clamped: return "clamped";
    case Resolution::MarkedMissing: return "missing";
    case Resolution::Undecided: return "undecided";
    }
    return "undecided";
}

// Row 1: two items target the same cell.
SameCellResult ConflictResolver::resolveSameCell(const SameCellInput& input)
{
    SameCellResult result;

    // Only the case where exactly one claim is verified is in the table. Both or neither: the
    // table gives no rule, so nothing is chosen (open question O-T06-1).
    if (input.first.verified == input.second.verified)
        return result;

    // Without a visible rectangle there is no free cell to search for.
    if (!input.layout.visible.isValid())
        return result;

    const SameCellClaim& keep = input.first.verified ? input.first : input.second;
    const SameCellClaim& move = input.first.verified ? input.second : input.first;

    result.keep = keep.item;
    result.move = move.item;

    // The kept item occupies the contested cell, so the spiral search must avoid it.
    std::vector<WorkspacePoint> occupied = input.occupied;
    occupied.push_back(input.cell);

    const IconSpatialLayoutEngine engine(input.layout);
    const PlacementResult placement = engine.place(input.cell, occupied);

    if (placement.found) {
        result.resolution = Resolution::Relocated;
        result.movedTo = placement.position;
        result.steps = placement.steps;
    } else {
        result.resolution = Resolution::Unplaceable;
        result.movedTo = input.cell;
        result.steps = placement.steps;
    }
    return result;
}

// Row 2: target outside visible desktop.
VisibleResult ConflictResolver::resolveOutsideVisible(WorkspacePoint target, WorkspaceBounds visible)
{
    VisibleResult result;
    result.position = target;

    if (!visible.isValid())
        return result;  // Undecided: no visible rectangle to clamp to.

    const bool inside = target.x >= visible.minX && target.x <= visible.maxX
                        && target.y >= visible.minY && target.y <= visible.maxY;
    if (inside) {
        result.resolution = Resolution::Unchanged;
        return result;
    }

    result.position.x = std::clamp(target.x, visible.minX, visible.maxX);
    result.position.y = std::clamp(target.y, visible.minY, visible.maxY);
    result.resolution = Resolution::Clamped;
    return result;
}

// Row 3: item deleted from shell. Never pruned.
Resolution ConflictResolver::resolveShellDeleted(bool presentInShell)
{
    return presentInShell ? Resolution::Unchanged : Resolution::MarkedMissing;
}

// Row 5: two shell items with the same key. Keep the first, report the rest.
DuplicateKeyResult ConflictResolver::resolveDuplicateKeys(const std::vector<std::string>& keysInShellOrder)
{
    DuplicateKeyResult result;
    std::unordered_map<std::string, bool> seen;
    seen.reserve(keysInShellOrder.size());

    for (std::size_t i = 0; i < keysInShellOrder.size(); ++i) {
        const auto inserted = seen.emplace(keysInShellOrder[i], true);
        if (inserted.second)
            result.kept.push_back(i);
        else
            result.reported.push_back(i);
    }
    return result;
}

} // namespace motiva::workspace::organization
