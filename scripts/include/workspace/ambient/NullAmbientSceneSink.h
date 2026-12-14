#pragma once

// M05-T02: null ambient sink. Accepts every call and discards it. Header-only: there is nothing
// to compute, so there is no source file.
//
// Required behaviour (M05 acceptance): wiring this sink in must give the same engine output and
// the same calls to other components as wiring no sink at all. Tests: WorkspaceAmbientSinkTests.cpp.
// Pure C++: no Qt GUI, no Win32, no shell writes.

#include "workspace/ambient/IAmbientSceneSink.h"

#include <string>

namespace motiva::workspace::ambient {

class NullAmbientSceneSink final : public IAmbientSceneSink {
public:
    void setScene(const AmbientScene& /*scene*/) override {}
    void removeScene(const std::string& /*monitorId*/) override {}
};

} // namespace motiva::workspace::ambient
