#include "workspace/CoordinateEngine.h"

#include <cmath>
#include <limits>

namespace motiva::workspace {

namespace {

// Round to nearest int, half away from zero. Values outside the int range saturate
// instead of invoking undefined behaviour on the cast.
int roundToInt(double v)
{
    constexpr double lo = static_cast<double>(std::numeric_limits<int>::min());
    constexpr double hi = static_cast<double>(std::numeric_limits<int>::max());
    const double r = std::round(v);
    if (r <= lo) return std::numeric_limits<int>::min();
    if (r >= hi) return std::numeric_limits<int>::max();
    return static_cast<int>(r);
}

} // namespace

CoordinateEngine::CoordinateEngine(const WorkspaceConfig& config)
    : m_config(config)
{
    if (!std::isfinite(m_config.scale) || m_config.scale <= 0.0) {
        m_config.scale = 1.0;
        m_sanitised = true;
    }
    if (!m_config.bounds.isValid()) {
        m_config.bounds = WorkspaceBounds{};
        m_sanitised = true;
    }
}

ShellPoint CoordinateEngine::toShell(WorkspacePoint p) const
{
    const WorkspacePoint c = clampToBounds(p);
    const double sx = static_cast<double>(m_config.origin.x) + m_config.scale * c.x;
    const double sy = static_cast<double>(m_config.origin.y) + m_config.scale * c.y;
    return ShellPoint{roundToInt(sx), roundToInt(sy)};
}

WorkspacePoint CoordinateEngine::toWorkspace(ShellPoint p) const
{
    const double wx = (static_cast<double>(p.x) - m_config.origin.x) / m_config.scale;
    const double wy = (static_cast<double>(p.y) - m_config.origin.y) / m_config.scale;
    return clampToBounds(WorkspacePoint{roundToInt(wx), roundToInt(wy)});
}

} // namespace motiva::workspace
