#pragma once

// M04-T06: pure conflict resolution rules for the organization engine. Each rule below is one row
// of the table in new-feature/ORGANIZATION_ENGINE.md section 6 ("Conflict resolution (FR-16)").
// Row numbers are the table's data rows, counted from the top (row 1 = "Two items target the same
// cell"). Pure C++: no Qt GUI, no Win32, no shell writes. The resolver only decides; the caller
// applies the decision through the position controller and does the logging.
//
// Implemented rows:
// - Row 1, "Two items target the same cell": the item already verified at the cell keeps it; the
//   other item moves to the nearest free cell found by IconSpatialLayoutEngine::place (spiral,
//   max 64 steps). No free cell gives Unplaceable. Implemented only when EXACTLY one of the two
//   claims is verified. When both or neither is verified the table does not say what to do, so the
//   result is Undecided (open question O-T06-1). Nothing is guessed.
// - Row 2, "Target outside visible desktop": clamp to the visible rectangle (Clamped), or leave an
//   inside target as it is (Unchanged). Invalid visible bounds give Undecided, because there is no
//   visible rectangle to clamp to. The resolver never returns an off-screen position.
// - Row 3, "Item deleted from shell": the item is kept in the model as missing (MarkedMissing).
//   Region and group membership are kept by the caller. Nothing is ever pruned automatically.
// - Row 5, "Two shell items with same key": the first occurrence is kept and each later
//   occurrence is reported, so the caller can log it. The first occurrence is the one earliest in
//   the input order.
//
// Not implemented (no guess; tests are skipped with the reason):
// - Row 4, "Item renamed": the table says to auto-match only when unambiguous and otherwise ask.
//   DATA_MODEL section Identity gives a candidate rule, but it needs the path-or-folder match to
//   be settled and the "ask" outcome has no pure representation yet (open question O-T06-2).
//   Not implemented.
//
// Missing from the table (no row exists; tests are skipped with the reason, open questions below):
// - Item placed on a region boundary (O-T06-3).
// - Group member outside bounds. GroupMoveCommand (M04-T05) already reports such a member as Failed,
//   but the table has no row for it (O-T06-4).
// - Placement that overlaps a region. ORGANIZATION section 3 says overlap is allowed and warned,
//   but the table has no row for it (O-T06-5).
//
// Coordinates are WorkspacePoint / WorkspaceBounds units. Item and key types: the ids are
// std::uint64_t, the same type as ItemId in workspace/WorkspaceModel.h. Keys are std::string.

#include "workspace/Types.h"
#include "workspace/organization/IconSpatialLayoutEngine.h"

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
    Undecided,      // the table does not decide this case; nothing is written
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
// (Relocated or Unplaceable). For Undecided, `keep` and `move` are 0 and nothing is chosen.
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
};

} // namespace motiva::workspace::organization
