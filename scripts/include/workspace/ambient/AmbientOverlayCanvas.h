#pragma once

// M05-T03: CPU-composed overlay frame. Rasterizes one AmbientScene (opaque background, region
// outlines, labels) into a Format_RGB32 image of the surface size. The renderer presents this image
// through its existing still-frame path (texture upload, Present, crossfade), so no second swap
// chain, visual or shader is needed.
//
// Uses QtGui only (QImage/QPainter), no Win32, no shell writes, no drawing outside the image.
// The caller owns when it is built: it is rebuilt when the scene changes, never per video frame.
// Tests: WorkspaceAmbientOverlayTests.cpp (includes this header directly, so the measured code is
// the shipped code).

#include "workspace/ambient/AmbientOverlayGeometry.h"
#include "workspace/ambient/AmbientSceneEngine.h"

#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QString>

namespace motiva::workspace::ambient {

// Returns an image of surfaceW x surfaceH, or a null image when the scene is not drawable or the
// surface size is not positive. Pixel content is deterministic for a given scene and size.
inline QImage buildAmbientCanvas(const AmbientScene& scene, int surfaceW, int surfaceH)
{
    if (surfaceW <= 0 || surfaceH <= 0 || !overlayIsDrawable(scene)) {
        return QImage();
    }
    QImage canvas(surfaceW, surfaceH, QImage::Format_RGB32);
    canvas.fill(QColor(16, 20, 28)); // opaque background; the overlay never leaves holes

    QPainter painter(&canvas);
    QPen pen(QColor(120, 200, 255));
    pen.setWidth(1);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    for (const AmbientRegion& region : scene.regions) {
        const PixelRect r = clipToSurface(region.outline, surfaceW, surfaceH);
        if (r.width == 0 || r.height == 0) {
            continue;
        }
        // The outline is the half-open box [x, x+width) x [y, y+height); the stroke sits on its
        // last pixel row and column so it stays inside the box.
        painter.drawRect(r.x, r.y, r.width - 1, r.height - 1);
        if (!region.label.empty()) {
            painter.drawText(r.x + 4, r.y + 14, QString::fromStdString(region.label));
        }
    }
    painter.end();
    return canvas;
}

} // namespace motiva::workspace::ambient
