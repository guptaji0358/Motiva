#include "workspace/ambient/WorkspaceVisualCoordinator.h"

namespace motiva::workspace::ambient {

void WorkspaceVisualCoordinator::bindSink(const std::string& monitorId, IAmbientSceneSink* sink)
{
    if (sink == nullptr) {
        m_sinks.erase(monitorId);
        return;
    }
    m_sinks[monitorId] = sink;
}

void WorkspaceVisualCoordinator::unbindSink(const std::string& monitorId)
{
    m_sinks.erase(monitorId);
}

bool WorkspaceVisualCoordinator::isBound(const std::string& monitorId) const
{
    return m_sinks.find(monitorId) != m_sinks.end();
}

WorkspaceVisualCoordinator::DeliveryResult
WorkspaceVisualCoordinator::deliver(const std::vector<AmbientScene>& scenes)
{
    DeliveryResult result;
    std::set<std::string> current;

    for (const AmbientScene& scene : scenes) {
        // A monitor listed twice in one pass is delivered once (first occurrence), as the engine does.
        if (!current.insert(scene.monitorId).second) {
            continue;
        }
        const auto it = m_sinks.find(scene.monitorId);
        if (it == m_sinks.end()) {
            ++result.unmatched;
            continue;
        }
        it->second->setScene(scene);
        ++result.delivered;
    }

    // Monitors that had a scene last time and do not have one now: tell their sink once.
    for (const std::string& id : m_lastDelivered) {
        if (current.count(id) != 0) {
            continue;
        }
        const auto it = m_sinks.find(id);
        if (it != m_sinks.end()) {
            it->second->removeScene(id);
            ++result.removed;
        }
    }

    m_lastDelivered = std::move(current);
    return result;
}

} // namespace motiva::workspace::ambient
