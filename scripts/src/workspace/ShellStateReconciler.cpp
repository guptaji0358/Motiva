#include "workspace/ShellStateReconciler.h"

#include <cstdlib>
#include <map>
#include <set>

namespace motiva::workspace {

namespace {

bool withinTolerance(ShellPoint a, ShellPoint b, int tolerance)
{
    return std::abs(a.x - b.x) <= tolerance && std::abs(a.y - b.y) <= tolerance;
}

} // namespace

ReconcilePlan reconcile(const WorkspaceModel& desired,
                        const std::vector<ShellItemSnapshot>& actual,
                        const ReconcileOptions& options)
{
    ReconcilePlan plan;

    if (!options.shellReady) {
        plan.waiting = true;
        return plan;
    }
    if (options.autoArrangeOn) {
        plan.preconditionFailed = true;
        return plan;
    }

    // Index the shell snapshot by key. A key seen twice is a conflict and is never matched.
    std::map<std::string, const ShellItemSnapshot*> shellByKey;
    std::set<std::string> duplicated;
    for (const ShellItemSnapshot& s : actual) {
        if (shellByKey.count(s.key) != 0) {
            duplicated.insert(s.key);
        } else {
            shellByKey[s.key] = &s;
        }
    }
    for (const std::string& key : duplicated) {
        plan.conflicts.push_back(key);
        shellByKey.erase(key);
    }

    // Model side: placed / diverged / missing.
    std::set<std::string> modelKeys;
    for (const WorkspaceItem& item : desired.items()) {
        if (item.key.empty()) {
            ++plan.modelItemsWithoutKey;
            continue;
        }
        modelKeys.insert(item.key);

        ReconcileEntry entry;
        entry.key = item.key;
        entry.desiredShell = desired.engine().toShell(item.position);

        if (duplicated.count(item.key) != 0) {
            continue;  // reported as a conflict only
        }
        auto it = shellByKey.find(item.key);
        if (it == shellByKey.end()) {
            plan.missing.push_back(entry);
            continue;
        }

        const ShellItemSnapshot& seen = *it->second;
        entry.observedKnown = seen.positionKnown;
        entry.observedShell = seen.position;

        if (seen.positionKnown && withinTolerance(seen.position, entry.desiredShell, options.toleranceShellPx)) {
            plan.placed.push_back(entry);
            continue;
        }

        plan.diverged.push_back(entry);
        if (options.applySavedLayout) {
            plan.toPosition.push_back(ReconcileWrite{entry.key, entry.desiredShell});
        }
    }

    // Shell side: items the model does not know about.
    for (const ShellItemSnapshot& s : actual) {
        if (modelKeys.count(s.key) != 0 || duplicated.count(s.key) != 0) {
            continue;
        }
        plan.addedUnknown.push_back(s.key);
        if (options.placeNewItems) {
            plan.pendingPlacement.push_back(s.key);
        }
    }

    return plan;
}

} // namespace motiva::workspace
