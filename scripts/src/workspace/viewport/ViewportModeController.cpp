#include "workspace/viewport/ViewportModeController.h"

namespace motiva::workspace::viewport {

ViewportModeController::ViewportModeController(const CameraConfig& config,
                                               MonitorTopologyManager& topology,
                                               MonitorViewportManager& viewports,
                                               IconWriter& icons)
    : topology_(topology), viewports_(viewports), icons_(icons), shared_(config)
{
}

bool ViewportModeController::setMode(ViewportMode target)
{
    if (target == mode_) {
        return false;
    }

    // Leaving Independent: keep the per-monitor records in memory so they can come back.
    if (mode_ == ViewportMode::Independent) {
        independentSnapshot_ = viewports_.serialize();
        hasSnapshot_ = true;
    }

    mode_ = target;

    // Entering Independent: restore the records exactly as they were when it was left.
    if (target == ViewportMode::Independent && hasSnapshot_) {
        viewports_.restore(independentSnapshot_, topology_.committed());
    }

    // icons_ is deliberately not touched: a mode switch performs zero shell/icon writes.
    return true;
}

void ViewportModeController::notifyTopology(const std::vector<ScreenInfo>& screens, std::int64_t nowMs)
{
    topology_.notify(screens, nowMs);
}

bool ViewportModeController::pollTopology(std::int64_t nowMs)
{
    if (!topology_.poll(nowMs).has_value()) {
        return false;
    }
    viewports_.sync(topology_.committed());
    return true;
}

} // namespace motiva::workspace::viewport
