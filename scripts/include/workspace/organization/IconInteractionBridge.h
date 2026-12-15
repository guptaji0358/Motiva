#pragma once

// M04-T07: pure bridge from reconciler-observed icon positions to `placed` updates for the
// workspace model. Pure C++: no Qt GUI, no Win32, no COM, and no shell writes. The bridge has no
// write path at all: it takes snapshots as input and returns updates as output. The caller decides
// whether and how to apply them to WorkspaceModel (for example through WorkspaceStateManager).
//
// Rules:
//  - Input is the same ShellItemSnapshot type the reconciler uses (workspace/ShellStateReconciler.h).
//  - The reference for an item is its last observed shell position. An item seen for the first time
//    is compared with where the model says it is (the model position converted to shell px), so an
//    unchanged item on its first sighting produces no update.
//  - A `placed` update is emitted only when the observed position changed from the reference AND the
//    converted workspace position differs from the model position. The converted position is clamped
//    by the model's CoordinateEngine, so an update is never outside the configured bounds.
//  - Items with no key, no known position, or a key the model does not know are not updates.
//    Unknown keys are reported (not added to the model), once per sighting or change.
//  - Duplicate keys in one snapshot: the first occurrence is used, later ones are ignored (the
//    reconciler already reports them as conflicts).
//  - The bridge keeps only the last observed shell position per key. It never mutates the model.

#include "workspace/ShellStateReconciler.h"
#include "workspace/Types.h"
#include "workspace/WorkspaceModel.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace motiva::workspace::organization {

// One move the model should record: the item and its new (clamped) workspace position.
struct PlacedUpdate {
    ItemId id = 0;
    WorkspacePoint position{};
};

// A shell item the model does not know. Reported only; the bridge never adds it.
struct UnknownObservation {
    std::string key;
    ShellPoint observed{};
};

struct InteractionResult {
    std::vector<PlacedUpdate> placed;        // known items whose position changed in the workspace
    std::vector<UnknownObservation> unknown; // shell items the model does not know (not added)
    std::size_t skippedNoKey = 0;            // snapshot items with an empty key
    std::size_t skippedNoPosition = 0;       // snapshot items whose position is not known
    std::size_t skippedDuplicate = 0;        // later occurrences of a key within one snapshot
};

class IconInteractionBridge {
public:
    // The model is read only. It must outlive the bridge.
    explicit IconInteractionBridge(const WorkspaceModel& model);

    // Feeds one shell snapshot and returns what changed since the previous one.
    InteractionResult observe(const std::vector<ShellItemSnapshot>& snapshot);

    // Forgets every last observation (for example after an Explorer restart).
    void reset();

    std::size_t trackedKeyCount() const { return m_lastObserved.size(); }

private:
    const WorkspaceModel& m_model;
    std::map<std::string, ShellPoint> m_lastObserved;
};

} // namespace motiva::workspace::organization
