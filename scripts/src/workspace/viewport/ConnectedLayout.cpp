// M03-T05: connected-mode maths. Pure C++; see ConnectedLayout.h.

#include "workspace/viewport/ConnectedLayout.h"

#include <algorithm>
#include <limits>

namespace motiva::workspace::viewport {

ConnectedLayout::ConnectedLayout(const std::vector<ScreenInfo>& screens)
{
    std::vector<ScreenInfo> usable;
    for (const ScreenInfo& s : MonitorTopologyManager::normalize(screens)) {
        if (s.width > 0 && s.height > 0) {
            usable.push_back(s);
        }
    }
    if (usable.empty()) {
        return;
    }

    long long minX = std::numeric_limits<long long>::max();
    long long minY = std::numeric_limits<long long>::max();
    long long maxX = std::numeric_limits<long long>::min();
    long long maxY = std::numeric_limits<long long>::min();
    for (const ScreenInfo& s : usable) {
        minX = std::min<long long>(minX, s.x);
        minY = std::min<long long>(minY, s.y);
        maxX = std::max<long long>(maxX, static_cast<long long>(s.x) + s.width);
        maxY = std::max<long long>(maxY, static_cast<long long>(s.y) + s.height);
    }

    sharedW_ = static_cast<int>(maxX - minX);
    sharedH_ = static_cast<int>(maxY - minY);

    monitors_.reserve(usable.size());
    for (const ScreenInfo& s : usable) {
        Monitor m;
        m.id = s.id;
        m.originX = static_cast<int>(static_cast<long long>(s.x) - minX);
        m.originY = static_cast<int>(static_cast<long long>(s.y) - minY);
        m.width = s.width;
        m.height = s.height;
        monitors_.push_back(m);
    }
}

WorkspaceBounds ConnectedLayout::sharedBounds() const
{
    if (!isValid()) {
        return WorkspaceBounds{0, 0, -1, -1}; // invalid: max < min
    }
    return WorkspaceBounds{0, 0, sharedW_ - 1, sharedH_ - 1};
}

std::optional<LocalPoint> ConnectedLayout::toLocal(const SharedPoint& shared) const
{
    for (const Monitor& m : monitors_) {
        const int lx = shared.x - m.originX;
        const int ly = shared.y - m.originY;
        if (lx >= 0 && lx < m.width && ly >= 0 && ly < m.height) {
            return LocalPoint{m.id, lx, ly};
        }
    }
    return std::nullopt;
}

std::optional<SharedPoint> ConnectedLayout::toShared(const std::string& monitorId, int localX, int localY) const
{
    for (const Monitor& m : monitors_) {
        if (m.id != monitorId) {
            continue;
        }
        if (localX < 0 || localX >= m.width || localY < 0 || localY >= m.height) {
            return std::nullopt;
        }
        return SharedPoint{m.originX + localX, m.originY + localY};
    }
    return std::nullopt;
}

std::optional<SharedPoint> ConnectedLayout::originOf(const std::string& monitorId) const
{
    for (const Monitor& m : monitors_) {
        if (m.id == monitorId) {
            return SharedPoint{m.originX, m.originY};
        }
    }
    return std::nullopt;
}

} // namespace motiva::workspace::viewport
