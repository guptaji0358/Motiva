#pragma once

// M05-T03: pure geometry used by the renderer's ambient overlay hook (D3DWallpaperRenderer).
// Header-only, no Qt, no Win32, no drawing: it only decides WHAT is drawn, the renderer decides HOW.
//
//   - overlayIsDrawable(): a scene can be drawn only if its monitor has a viewport record and a
//     positive pixel size. An empty scene (hasViewport == false, M05-T01) draws nothing.
//   - clipToSurface(): intersects a monitor-local pixel rectangle with the surface [0,w) x [0,h).
//     Outlines from AmbientSceneEngine are already inside the visible rect; this guards against a
//     surface that was resized after the scene was built.

#include "workspace/ambient/AmbientSceneEngine.h"

namespace motiva::workspace::ambient {

inline bool overlayIsDrawable(const AmbientScene& scene)
{
    return scene.hasViewport && scene.widthPx > 0 && scene.heightPx > 0;
}

// Returns the part of `r` inside [0,surfaceW) x [0,surfaceH). An empty PixelRect (width or height
// <= 0) comes back empty (width == 0 and height == 0).
inline PixelRect clipToSurface(const PixelRect& r, int surfaceW, int surfaceH)
{
    const int left = r.x < 0 ? 0 : r.x;
    const int top = r.y < 0 ? 0 : r.y;
    const int right = (r.x + r.width > surfaceW) ? surfaceW : r.x + r.width;
    const int bottom = (r.y + r.height > surfaceH) ? surfaceH : r.y + r.height;
    if (r.width <= 0 || r.height <= 0 || right <= left || bottom <= top) {
        return PixelRect{0, 0, 0, 0};
    }
    return PixelRect{left, top, right - left, bottom - top};
}

} // namespace motiva::workspace::ambient
