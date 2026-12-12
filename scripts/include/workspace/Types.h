#pragma once

// Value types for the Living Workspace (M02). Pure C++: no Qt, no Win32, no COM.

namespace motiva::workspace {

// A position in workspace units (device-independent, integer grid).
struct WorkspacePoint {
    int x = 0;
    int y = 0;
};

// A position in shell pixels (the coordinate space the Windows desktop uses).
struct ShellPoint {
    int x = 0;
    int y = 0;
};

inline bool operator==(const WorkspacePoint& a, const WorkspacePoint& b)
{
    return a.x == b.x && a.y == b.y;
}

inline bool operator==(const ShellPoint& a, const ShellPoint& b)
{
    return a.x == b.x && a.y == b.y;
}

// Inclusive rectangle of allowed workspace positions. This is data, not a constant:
// callers choose the bounds, so a larger workspace can be configured later (D-011).
struct WorkspaceBounds {
    int minX = 0;
    int minY = 0;
    int maxX = 0;
    int maxY = 0;

    bool isValid() const { return maxX >= minX && maxY >= minY; }

    WorkspacePoint clamp(WorkspacePoint p) const
    {
        if (p.x < minX) p.x = minX;
        if (p.x > maxX) p.x = maxX;
        if (p.y < minY) p.y = minY;
        if (p.y > maxY) p.y = maxY;
        return p;
    }
};

// Mapping between workspace and shell pixels, plus the allowed workspace area.
//   shell = origin + round(workspace * scale)
// `scale` is the shell pixels per workspace unit (1.5 = 150 %).
struct WorkspaceConfig {
    ShellPoint origin{};          // shell position of workspace (0, 0); may be negative
    double scale = 1.0;           // must be finite and > 0
    WorkspaceBounds bounds{};     // must be valid (max >= min)
};

} // namespace motiva::workspace
