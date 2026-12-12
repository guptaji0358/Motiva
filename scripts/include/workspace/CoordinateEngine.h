#pragma once

#include "workspace/Types.h"

namespace motiva::workspace {

// Pure conversion between workspace units and shell pixels (M02-T01, D-007).
//
// Rules:
//  - Positions are clamped to the configured bounds before conversion and the
//    result of toWorkspace() is clamped too. Out-of-bounds input is never passed through.
//  - Rounding is round-half-away-from-zero (std::round) in both directions.
//  - Round trips are exact (workspace -> shell -> workspace) for scale >= 1.
//    Below 1 a shell pixel covers more than one workspace unit, so information is lost.
//  - An invalid config is sanitised, not rejected: a non-finite or non-positive scale
//    becomes 1.0 and invalid bounds become the single point (0, 0). wasSanitised() reports it.
class CoordinateEngine {
public:
    explicit CoordinateEngine(const WorkspaceConfig& config);

    // The config actually in use (after sanitising).
    const WorkspaceConfig& config() const { return m_config; }
    bool wasSanitised() const { return m_sanitised; }

    WorkspacePoint clampToBounds(WorkspacePoint p) const { return m_config.bounds.clamp(p); }

    ShellPoint toShell(WorkspacePoint p) const;
    WorkspacePoint toWorkspace(ShellPoint p) const;

private:
    WorkspaceConfig m_config;
    bool m_sanitised = false;
};

} // namespace motiva::workspace
