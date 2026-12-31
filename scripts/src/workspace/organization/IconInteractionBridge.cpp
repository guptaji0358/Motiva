#include "workspace/organization/IconInteractionBridge.h"

#include <set>

namespace motiva::workspace::organization {

namespace {

bool samePoint(ShellPoint a, ShellPoint b)
{
    return a.x == b.x && a.y == b.y;
}

} // namespace

IconInteractionBridge::IconInteractionBridge(const WorkspaceModel& model)
    : m_model(model)
{
}

InteractionResult IconInteractionBridge::observe(const std::vector<ShellItemSnapshot>& snapshot)
{
    InteractionResult result;

    // Index the model by key once per call. Items with an empty key cannot be matched.
    std::map<std::string, const WorkspaceItem*> byKey;
    // items() returns by value: the vector must outlive byKey, which points into it.
    const std::vector<WorkspaceItem> modelItems = m_model.items();
    for (const WorkspaceItem& item : modelItems) {
        if (!item.key.empty() && byKey.count(item.key) == 0) {
            byKey.emplace(item.key, &item);
        }
    }

    const CoordinateEngine& engine = m_model.engine();
    std::set<std::string> seenThisSnapshot;

    for (const ShellItemSnapshot& entry : snapshot) {
        if (entry.key.empty()) {
            ++result.skippedNoKey;
            continue;
        }
        if (!entry.positionKnown) {
            ++result.skippedNoPosition;
            continue;
        }
        if (!seenThisSnapshot.insert(entry.key).second) {
            ++result.skippedDuplicate;
            continue;
        }

        const ShellPoint observed = entry.position;
        const auto last = m_lastObserved.find(entry.key);
        const auto known = byKey.find(entry.key);

        if (known == byKey.end()) {
            // Not in the model: report on first sighting or when it moved; never add it.
            if (last == m_lastObserved.end() || !samePoint(last->second, observed)) {
                result.unknown.push_back(UnknownObservation{entry.key, observed});
            }
            m_lastObserved[entry.key] = observed;
            continue;
        }

        const WorkspaceItem& item = *known->second;
        // Reference: last observation, or on first sighting the model's own shell position.
        const ShellPoint reference = (last != m_lastObserved.end())
                                         ? last->second
                                         : engine.toShell(item.position);

        if (!samePoint(reference, observed)) {
            const WorkspacePoint target = engine.toWorkspace(observed);
            if (!(target == item.position)) {
                result.placed.push_back(PlacedUpdate{item.id, target});
            }
        }
        m_lastObserved[entry.key] = observed;
    }

    return result;
}

void IconInteractionBridge::reset()
{
    m_lastObserved.clear();
}

} // namespace motiva::workspace::organization
