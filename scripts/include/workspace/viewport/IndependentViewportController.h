#pragma once

// M03-T06: independent mode (ambient-only) for the Multi-monitor viewport system.
// In Independent mode, per-monitor viewport records (MonitorViewportManager, M03-T03) drive
// only the AmbientScene input, through the AmbientSceneSink interface below. The real
// AmbientScene is an M05 deliverable; M03 stubs the boundary and tests use a fake sink.
// Pure C++: no Qt GUI, no Win32, no shell writes. Icons are never touched (no IconWriter here).
//
// Rules:
//  - Only the sink receives viewport state. Nothing else is fed.
//  - A record change updates only that monitor's sink entry (recordChanged).
//  - A disconnected monitor is removed from the sink and is not fed again until it returns.
//  - Outside Independent mode the controller feeds nothing; any entries it had are removed.

#include "workspace/viewport/MonitorViewportManager.h"
#include "workspace/viewport/ViewportCamera.h"
#include "workspace/viewport/ViewportModeController.h"

#include <map>
#include <string>

namespace motiva::workspace::viewport {

// Input boundary of the ambient renderer (M05). One entry per connected monitor, keyed by
// the stable monitor ID.
class AmbientSceneSink {
public:
    virtual ~AmbientSceneSink() = default;
    virtual void setViewport(const std::string& monitorId, const ViewRect& rect) = 0;
    virtual void removeViewport(const std::string& monitorId) = 0;
};

class IndependentViewportController {
public:
    IndependentViewportController(const ViewportModeController& mode,
                                  MonitorViewportManager& viewports,
                                  AmbientSceneSink& sink);

    // Feeds every connected monitor's visible rect, removes entries for monitors that are
    // gone or disconnected. Only sends what changed since the last call.
    void syncAll();

    // Feeds or removes one monitor after its record changed. Other monitors are not touched.
    void recordChanged(const std::string& monitorId);

    // Number of monitors currently fed to the sink.
    std::size_t fedCount() const { return fed_.size(); }

private:
    bool active() const;
    void feed(const std::string& monitorId, const MonitorViewportRecord& record);
    void unfeed(const std::string& monitorId);

    const ViewportModeController& mode_;
    MonitorViewportManager& viewports_;
    AmbientSceneSink& sink_;
    std::map<std::string, ViewRect> fed_;
};

} // namespace motiva::workspace::viewport
