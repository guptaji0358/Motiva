#pragma once

// M05-T04: coordinator that routes per-monitor AmbientScene output (AmbientSceneEngine, M05-T01)
// to the IAmbientSceneSink bound to the same monitor ID.
//
// Matching: by the stable monitor ID (MonitorTopologyManager ScreenInfo::id, R-07). A scene is
// delivered to the sink bound under scene.monitorId, exact string match (case-sensitive).
//
// Contract:
//   - Monitors without a bound sink are skipped and counted as unmatched. Nothing is called on them.
//   - With no sink bound at all, deliver() makes no sink calls: the same as today (default-off).
//   - A monitor delivered on an earlier call but absent from the current scene list gets
//     removeScene() once on its bound sink. Removing it again on later calls does nothing.
//   - Sinks are not owned. The caller keeps each bound sink alive while it is bound, or unbinds it first.
//   - Pure C++: no Qt GUI, no Win32, no drawing, no shell writes. Scenes are never changed.

#include "workspace/ambient/AmbientSceneEngine.h"
#include "workspace/ambient/IAmbientSceneSink.h"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace motiva::workspace::ambient {

class WorkspaceVisualCoordinator {
public:
    // Counts for one deliver() call.
    struct DeliveryResult {
        int delivered = 0; // setScene() calls made
        int unmatched = 0; // scenes whose monitor had no bound sink
        int removed = 0;   // removeScene() calls made for monitors that left the scene list
    };

    // Binds `sink` to `monitorId`. Binding again replaces the previous sink for that monitor.
    // A null sink is ignored (same as unbinding).
    void bindSink(const std::string& monitorId, IAmbientSceneSink* sink);

    // Removes the binding for `monitorId`. Unknown IDs are ignored. Does not call the sink.
    void unbindSink(const std::string& monitorId);

    // True when `monitorId` currently has a sink bound.
    bool isBound(const std::string& monitorId) const;

    // Routes the scenes from one engine pass. `scenes` is the full current list (one entry per
    // monitor). Scenes are delivered in list order; a monitor that was delivered before and is
    // missing from `scenes` gets removeScene() on its bound sink.
    DeliveryResult deliver(const std::vector<AmbientScene>& scenes);

private:
    std::map<std::string, IAmbientSceneSink*> m_sinks;
    std::set<std::string> m_lastDelivered; // monitor IDs that had a scene in the previous deliver()
};

} // namespace motiva::workspace::ambient
