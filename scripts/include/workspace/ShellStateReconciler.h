#pragma once

// Reconciler: compares the saved workspace model with a shell snapshot (M02-T06).
// Pure function, no I/O, no Win32, no COM (D-007). It produces a plan; the coordinator
// decides whether any write happens (PERSISTENCE §3: writes only after the plan is accepted).
//
// Defaults follow PERSISTENCE §3:
//  - position differs -> report only; a write is planned only when applySavedLayout is on;
//  - item in shell but not in model -> addedUnknown; placement only when placeNewItems is on
//    (free-slot placement is not implemented here, so it is reported as pendingPlacement);
//  - item in model but not in shell -> missing (kept, never deleted);
//  - shell not ready -> waiting, nothing else is done;
//  - auto-arrange on -> preconditionFailed, nothing is written.

#include "workspace/CoordinateEngine.h"
#include "workspace/Types.h"
#include "workspace/WorkspaceModel.h"

#include <string>
#include <vector>

namespace motiva::workspace {

// One item as the shell reports it. `key` is the identity key (see IdentityResolver).
struct ShellItemSnapshot {
    std::string key;
    ShellPoint position{};
    bool positionKnown = false;
};

struct ReconcileOptions {
    bool shellReady = true;
    bool autoArrangeOn = false;
    bool applySavedLayout = false;   // default off: report, do not write
    bool placeNewItems = false;      // default off: leave where Windows put it
    int toleranceShellPx = 2;        // allowed difference per axis (contract: +-2 px)
};

// One reconciled item. `desiredShell` is the saved position converted to shell px.
struct ReconcileEntry {
    std::string key;
    ShellPoint desiredShell{};
    ShellPoint observedShell{};
    bool observedKnown = false;
};

// A planned position write (shell px). Never executed by the reconciler itself.
struct ReconcileWrite {
    std::string key;
    ShellPoint target{};
};

struct ReconcilePlan {
    bool waiting = false;              // shell not ready: retry with backoff
    bool preconditionFailed = false;   // auto-arrange on: no writes allowed
    std::vector<ReconcileEntry> placed;        // within tolerance: mark placed
    std::vector<ReconcileEntry> diverged;      // outside tolerance or position unknown
    std::vector<ReconcileEntry> missing;       // in model, not in shell: keep as missing
    std::vector<std::string> addedUnknown;     // in shell, not in model
    std::vector<std::string> pendingPlacement; // addedUnknown that would need a free slot (placeNewItems on)
    std::vector<std::string> conflicts;        // shell key seen more than once
    std::size_t modelItemsWithoutKey = 0;      // skipped: no identity key
    std::vector<ReconcileWrite> toPosition;   // writes; empty unless applySavedLayout and allowed
};

ReconcilePlan reconcile(const WorkspaceModel& desired,
                        const std::vector<ShellItemSnapshot>& actual,
                        const ReconcileOptions& options);

} // namespace motiva::workspace
