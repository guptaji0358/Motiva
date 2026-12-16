#pragma once

// M03-T01: pure viewport camera for the Multi-monitor viewport system.
// Pan, zoom, clamp, aspect and bounds. No Qt, no Win32, no COM.
// Viewport records are advisory (M03 recovery rule): this class holds no
// icon state and writes nothing to the shell.

#include "workspace/Types.h"

namespace motiva::workspace::viewport {

// Visible area in workspace units. Doubles, because zoom makes it fractional.
struct ViewRect {
    double x = 0.0; // left
    double y = 0.0; // top
    double w = 0.0;
    double h = 0.0;
};

struct CameraConfig {
    WorkspaceBounds bounds;   // inclusive workspace rectangle (D-011: data, not a constant)
    double minZoom = 0.25;    // zoom 1.0 = one shell pixel per workspace unit
    double maxZoom = 4.0;
};

class ViewportCamera {
public:
    explicit ViewportCamera(const CameraConfig& config);

    // Surface size in shell pixels. Returns false (and changes nothing) unless both are > 0.
    bool setSurface(int widthPx, int heightPx);

    // Sets the zoom, clamped to [minZoom, maxZoom]. Returns the effective zoom.
    // Non-finite or non-positive input is ignored and the current zoom is returned.
    double setZoom(double zoom);

    // Sets the centre in workspace units, clamped so the view stays inside the bounds.
    void setCenter(double x, double y);

    // Pans by a delta in surface pixels (dragging the content by dxPx, dyPx).
    void pan(double dxPx, double dyPx);

    // Multiplies the zoom by factor (> 0) and keeps the workspace point under the
    // surface pixel (anchorPxX, anchorPxY) fixed, where the bounds allow it.
    void zoomAt(double factor, double anchorPxX, double anchorPxY);

    // Visible rectangle in workspace units for the current centre, zoom and surface.
    ViewRect visibleRect() const;

    // Surface width / height. Returns 0 while the surface is unset.
    double aspect() const;

    double zoom() const { return zoom_; }
    double centerX() const { return centerX_; }
    double centerY() const { return centerY_; }
    int surfaceWidth() const { return surfaceW_; }
    int surfaceHeight() const { return surfaceH_; }

private:
    void clampCenter();

    CameraConfig config_;
    int surfaceW_ = 0;
    int surfaceH_ = 0;
    double zoom_ = 1.0;
    double centerX_ = 0.0;
    double centerY_ = 0.0;
};

} // namespace motiva::workspace::viewport
