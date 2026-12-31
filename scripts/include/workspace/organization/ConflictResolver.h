#pragma once

// M04-T06: pure conflict resolution rules for the organization engine. Each rule below is one row
// of the table in new-feature/ORGANIZATION_ENGINE.md section 6 ("Conflict resolution (FR-16)").
// Row numbers are the table's data rows, counted from the top (row 1 = "Two items target the same
// cell"). Pure C++: no Qt GUI, no Win32, no shell writes. The resolver only decides; the caller
// applies the decision through the position controller and does the logging.
//
// Rows:
// - Row 1, "Two items target the same cell": when exactly one claim is verified, that item keeps the
//   cell; the other moves to the nearest free cell found by IconSpatialLayoutEngine::place (spiral,
//   max 64 steps). When neither is verified, the lower item ID keeps the cell and the other moves
//   the same way. When both are verified, nothing moves and the result is Reported (O-T06-1).
//   No free cell gives Unplaceable.
// - Row 2, "Target outside visible desktop": clamp to the visible rectangle (Clamped), or leave an
//   inside target as it is (Unchanged). Invalid visible bounds give Undecided, because there is no
//   visible rectangle to clamp to. The resolver never returns an off-screen position.
// - Row 3, "Item deleted from shell": the item is kept in the model as missing (MarkedMissing).
//   Region and group membership are kept by the caller. Nothing is ever pruned automatically.
// - Row 4, "Item renamed" (O-T06-2): implemented by findRenameCandidate in
//   workspace/IdentityResolver.h (NTFS file ID equality only), not here.
// - Row 5, "Two shell items with same key": the first occurrence is kept and each later
//   occurrence is reported, so the caller can log it. The first occurrence is the one earliest in
//   the input order.
// - Row 6, "Item on a region boundary" (O-T06-3): SpatialRegionManager::contains (half-open).
// - Row 7, "Group member outside bounds" (O-T06-4): implemented by GroupMoveCommand (the member is
//   Failed, not clamped, and the group result is partial), not here.
// - Row 8, "Placement overlaps a region" (O-T06-5): allowed with a warning; the position is never
//   changed because of a region.
//
// Coordinates are WorkspacePoint / WorkspaceBounds units. Item and key types: the ids are
// std::uint64_t, the same type as ItemId in workspace/WorkspaceModel.h. Keys are std::string.

#include "workspace/Types.h"
#include "workspace/organization/IconSpatialLayoutEngine.h"
#include "workspace/organization/SpatialRegionManager.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace motiva::workspace::organization {

enum class Resolution {
    Unchanged,      // target already valid (row 2 inside visible, row 3 present in shell)
    Kept,           // row 1 winner keeps its cell (reported together with Relocated)
    Relocated,      // row 1 loser moved to the nearest free cell
    Unplaceable,    // row 1 loser: no free cell within 64 steps; the caller marks it `unplaceable`
    Clamped,        // row 2: moved onto the visible rectangle (record `clamped`)
    MarkedMissing,  // row 3: kept in the model as `missing`
    Undecided,      // the input cannot be decided (for example invalid bounds); nothing is written
    Reported,       // row 1, both verified: nothing moves; the caller reports the conflict
    Warned,         // row 8: allowed, but the position is inside one or more regions
};

// Text for logs and tests. Stable strings, not user-facing copy.
const char* toString(Resolution resolution);

// Row 1 input: two items target the same cell. `verified` means the caller has verified that
// item's current position in the shell (the table's "already verified at that position").
struct SameCellClaim {
    std::uint64_t item = 0;
    bool verified = false;
};

struct SameCellInput {
    SameCellClaim first{};
    SameCellClaim second{};
    WorkspacePoint cell{};                     // the contested target cell
    std::vector<WorkspacePoint> occupied;      // other occupied positions (not the contested pair)
    IconLayoutConfig layout{};                 // visible bounds and snap config for the spiral search
};

// Row 1 result. `keep` is the item left at its cell (Kept). `move` is the item sent elsewhere
// (Relocated or Unplaceable). For Reported and Undecided, `keep` and `move` are 0 and nothing is
// chosen.
struct SameCellResult {
    Resolution resolution = Resolution::Undecided;
    std::uint64_t keep = 0;
    std::uint64_t move = 0;
    WorkspacePoint movedTo{};   // Relocated: the free cell. Unplaceable: the caller's target cell.
    int steps = 0;              // spiral steps used (Relocated)
};

// Row 2 result. `position` is always inside the visible bounds when the resolution is Clamped or
// Unchanged.
struct VisibleResult {
    Resolution resolution = Resolution::Undecided;
    WorkspacePoint position{};
};

// Row 5 result. `kept` holds the index of the first occurrence of each distinct key, in input
// order. `reported` holds the index of every later occurrence, which the caller logs.
struct DuplicateKeyResult {
    std::vector<std::size_t> kept;
    std::vector<std::size_t> reported;
};

// Row 8 result. `position` is always the requested position. `regions` holds the ids of the regions
// that contain it, in input order; it is empty when the resolution is Unchanged.
struct RegionOverlapResult {
    Resolution resolution = Resolution::Unchanged;
    WorkspacePoint position{};
    std::vector<organization::RegionId> regions;
};

class ConflictResolver {
public:
    ConflictResolver() = default;

    // Row 1: two items target the same cell.
    static SameCellResult resolveSameCell(const SameCellInput& input);

    // Row 2: target outside visible desktop. Clamp to `visible` (Clamped), or keep an inside target
    // (Unchanged). Invalid `visible` (max < min) gives Undecided and `position` = `target`.
    static VisibleResult resolveOutsideVisible(WorkspacePoint target, WorkspaceBounds visible);

    // Row 3: item deleted from the shell. `presentInShell` true gives Unchanged; false gives
    // MarkedMissing. Nothing is removed in either case.
    static Resolution resolveShellDeleted(bool presentInShell);

    // Row 5: two shell items with the same key. Keeps the first occurrence, reports the rest.
    static DuplicateKeyResult resolveDuplicateKeys(const std::vector<std::string>& keysInShellOrder);

    // Row 8: placement over a region. Warned when any region contains `position` (half-open, row 6),
    // else Unchanged. Nothing is moved.
    static RegionOverlapResult resolveRegionOverlap(WorkspacePoint position,
                                                    const std::vector<SpatialRegion>& regions);
};

} // namespace motiva::workspace::organization
