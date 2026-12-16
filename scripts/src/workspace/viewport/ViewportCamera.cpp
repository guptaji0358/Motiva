#include "workspace/viewport/ViewportCamera.h"

#include <algorithm>
#include <cmath>

namespace motiva::workspace::viewport {

namespace {

bool finitePositive(double v)
{
    return std::isfinite(v) && v > 0.0;
}

} // namespace

ViewportCamera::ViewportCamera(const CameraConfig& config)
    : config_(config)
{
    if (!finitePositive(config_.minZoom)) {
        config_.minZoom = 0.25;
    }
    if (!finitePositive(config_.maxZoom) || config_.maxZoom < config_.minZoom) {
        config_.maxZoom = std::max(config_.minZoom, 4.0);
    }
    // Start centred on the bounds (inclusive, so the width is max - min + 1).
    centerX_ = (config_.bounds.minX + config_.bounds.maxX + 1) / 2.0;
    centerY_ = (config_.bounds.minY + config_.bounds.maxY + 1) / 2.0;
}

bool ViewportCamera::setSurface(int widthPx, int heightPx)
{
    if (widthPx <= 0 || heightPx <= 0) {
        return false;
    }
    surfaceW_ = widthPx;
    surfaceH_ = heightPx;
    clampCenter();
    return true;
}

double ViewportCamera::setZoom(double zoom)
{
    if (!finitePositive(zoom)) {
        return zoom_;
    }
    zoom_ = std::clamp(zoom, config_.minZoom, config_.maxZoom);
    clampCenter();
    return zoom_;
}

void ViewportCamera::setCenter(double x, double y)
{
    if (!std::isfinite(x) || !std::isfinite(y)) {
        return;
    }
    centerX_ = x;
    centerY_ = y;
    clampCenter();
}

void ViewportCamera::pan(double dxPx, double dyPx)
{
    if (!std::isfinite(dxPx) || !std::isfinite(dyPx)) {
        return;
    }
    // Dragging content right moves the view left in workspace units.
    setCenter(centerX_ - dxPx / zoom_, centerY_ - dyPx / zoom_);
}

void ViewportCamera::zoomAt(double factor, double anchorPxX, double anchorPxY)
{
    if (!finitePositive(factor) || surfaceW_ <= 0 || surfaceH_ <= 0) {
        return;
    }
    if (!std::isfinite(anchorPxX) || !std::isfinite(anchorPxY)) {
        return;
    }
    const double oldZoom = zoom_;
    const double newZoom = std::clamp(oldZoom * factor, config_.minZoom, config_.maxZoom);
    if (newZoom == oldZoom) {
        return;
    }
    // Workspace point under the anchor before the change.
    const double offX = anchorPxX - surfaceW_ / 2.0;
    const double offY = anchorPxY - surfaceH_ / 2.0;
    const double worldX = centerX_ + offX / oldZoom;
    const double worldY = centerY_ + offY / oldZoom;

    zoom_ = newZoom;
    // Keep the same workspace point under the anchor at the new zoom.
    setCenter(worldX - offX / newZoom, worldY - offY / newZoom);
}

ViewRect ViewportCamera::visibleRect() const
{
    ViewRect r;
    r.w = surfaceW_ / zoom_;
    r.h = surfaceH_ / zoom_;
    r.x = centerX_ - r.w / 2.0;
    r.y = centerY_ - r.h / 2.0;
    return r;
}

double ViewportCamera::aspect() const
{
    if (surfaceW_ <= 0 || surfaceH_ <= 0) {
        return 0.0;
    }
    return static_cast<double>(surfaceW_) / static_cast<double>(surfaceH_);
}

void ViewportCamera::clampCenter()
{
    const WorkspaceBounds& b = config_.bounds;
    if (!b.isValid()) {
        return;
    }
    const double boundsLeft = b.minX;
    const double boundsRight = static_cast<double>(b.maxX) + 1.0; // exclusive edge
    const double boundsTop = b.minY;
    const double boundsBottom = static_cast<double>(b.maxY) + 1.0;

    if (surfaceW_ > 0) {
        const double halfW = (surfaceW_ / zoom_) / 2.0;
        const double lo = boundsLeft + halfW;
        const double hi = boundsRight - halfW;
        // When the view is wider than the bounds, centre it horizontally.
        centerX_ = (lo > hi) ? (boundsLeft + boundsRight) / 2.0 : std::clamp(centerX_, lo, hi);
    }
    if (surfaceH_ > 0) {
        const double halfH = (surfaceH_ / zoom_) / 2.0;
        const double lo = boundsTop + halfH;
        const double hi = boundsBottom - halfH;
        centerY_ = (lo > hi) ? (boundsTop + boundsBottom) / 2.0 : std::clamp(centerY_, lo, hi);
    }
}

} // namespace motiva::workspace::viewport
