#include "workspace/viewport/IndependentViewportController.h"

namespace motiva::workspace::viewport {

namespace {

bool sameRect(const ViewRect& a, const ViewRect& b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

} // namespace

IndependentViewportController::IndependentViewportController(const ViewportModeController& mode,
                                                             MonitorViewportManager& viewports,
                                                             AmbientSceneSink& sink)
    : mode_(mode), viewports_(viewports), sink_(sink)
{
}

bool IndependentViewportController::active() const
{
    return mode_.mode() == ViewportMode::Independent;
}

void IndependentViewportController::feed(const std::string& monitorId, const MonitorViewportRecord& record)
{
    const ViewRect rect = record.camera.visibleRect();
    const auto it = fed_.find(monitorId);
    if (it != fed_.end() && sameRect(it->second, rect)) {
        return; // unchanged: nothing to send
    }
    fed_[monitorId] = rect;
    sink_.setViewport(monitorId, rect);
}

void IndependentViewportController::unfeed(const std::string& monitorId)
{
    if (fed_.erase(monitorId) != 0) {
        sink_.removeViewport(monitorId);
    }
}

void IndependentViewportController::syncAll()
{
    // Drop entries for monitors that are no longer wanted: all of them outside Independent,
    // and any that are unknown or disconnected inside it.
    const std::vector<std::string> ids = viewports_.monitorIds();
    std::vector<std::string> stale;
    for (const auto& entry : fed_) {
        bool wanted = false;
        if (active()) {
            const MonitorViewportRecord* r = viewports_.record(entry.first);
            wanted = r != nullptr && r->connected;
        }
        if (!wanted) {
            stale.push_back(entry.first);
        }
    }
    for (const auto& id : stale) {
        unfeed(id);
    }

    if (!active()) {
        return;
    }
    for (const auto& id : ids) {
        const MonitorViewportRecord* r = viewports_.record(id);
        if (r != nullptr && r->connected) {
            feed(id, *r);
        }
    }
}

void IndependentViewportController::recordChanged(const std::string& monitorId)
{
    const MonitorViewportRecord* r = viewports_.record(monitorId);
    if (active() && r != nullptr && r->connected) {
        feed(monitorId, *r);
    } else {
        unfeed(monitorId);
    }
}

} // namespace motiva::workspace::viewport
