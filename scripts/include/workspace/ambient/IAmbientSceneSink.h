#pragma once

// M05-T02: sink interface for ambient scenes. A sink receives the per-monitor AmbientScene that
// AmbientSceneEngine builds (M05-T01) and can remove a monitor's scene when that monitor goes away.
// The interface is pure: no Qt GUI, no Win32, no drawing, no shell writes.
//
// Contract:
//   - setScene() is called with the scene for one monitor. Calling it again for the same monitor
//     replaces that monitor's previous scene.
//   - removeScene() is called when a monitor is no longer present. Removing an unknown monitor
//     must be harmless.
//   - Sinks never change the scene they are given and never feed anything back into the engine.
//
// The real implementation (T03/T04, WallpaperWindow wiring) is separate. NullAmbientSceneSink
// (NullAmbientSceneSink.h) is the no-op implementation, which must behave like having no sink.

#include "workspace/ambient/AmbientSceneEngine.h"

#include <string>

namespace motiva::workspace::ambient {

class IAmbientSceneSink {
public:
    virtual ~IAmbientSceneSink() = default;

    // Receives the current scene for one monitor (replaces that monitor's previous scene).
    virtual void setScene(const AmbientScene& scene) = 0;

    // Removes the scene for a monitor that is no longer present. Unknown IDs are ignored.
    virtual void removeScene(const std::string& monitorId) = 0;
};

} // namespace motiva::workspace::ambient
