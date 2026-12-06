#pragma once

#include <QRect>
#include <QVector>

// Pure rectangle arithmetic and playback policy for occlusion handling (no
// Win32, unit-tested in scripts/tests/OcclusionTests.cpp). All rects are in
// physical virtual-desktop pixels.
namespace Occlusion {

// Parts of `target` not covered by any rect in `covers`, as disjoint rects.
// Empty result = target fully covered (or target itself empty).
inline QVector<QRect> visibleParts(const QRect& target, const QVector<QRect>& covers) {
    QVector<QRect> parts;
    if (target.isEmpty()) {
        return parts;
    }
    parts.append(target);
    for (const QRect& cover : covers) {
        QVector<QRect> next;
        for (const QRect& p : parts) {
            const QRect hit = p.intersected(cover);
            if (hit.isEmpty()) {
                next.append(p);
                continue;
            }
            // Up to four remainders: above, below, left, right of the hit.
            if (hit.top() > p.top()) {
                next.append(QRect(p.left(), p.top(), p.width(), hit.top() - p.top()));
            }
            if (hit.bottom() < p.bottom()) {
                next.append(QRect(p.left(), hit.bottom() + 1, p.width(), p.bottom() - hit.bottom()));
            }
            if (hit.left() > p.left()) {
                next.append(QRect(p.left(), hit.top(), hit.left() - p.left(), hit.height()));
            }
            if (hit.right() < p.right()) {
                next.append(QRect(hit.right() + 1, hit.top(), p.right() - hit.right(), hit.height()));
            }
        }
        parts.swap(next);
        if (parts.isEmpty()) {
            break;
        }
    }
    return parts;
}

// Beyond this many pieces the renderer draws their bounding rect instead.
constexpr int kMaxClipRects = 8;

// Surface-local rects to redraw. Empty result = redraw the whole surface
// (used when nothing is hidden, and also when everything is: that case is
// handled by not rendering at all).
inline QVector<QRect> clipRects(const QRect& surface, const QVector<QRect>& covers) {
    QVector<QRect> parts = visibleParts(surface, covers);
    if (parts.size() > kMaxClipRects) {
        QRect bounds;
        for (const QRect& p : parts) {
            bounds = bounds.united(p);
        }
        parts = {bounds};
    }
    if (parts.size() == 1 && parts.first() == surface) {
        return {};
    }
    for (QRect& p : parts) {
        p.translate(-surface.topLeft());
    }
    return parts;
}

enum class PlaybackMode {
    Normal,      // decode, convert, present
    HoldFrames,  // keep decoding (audio audible); skip frame conversion
    Suspended    // pause decoding; position is kept
};

inline PlaybackMode choosePlaybackMode(bool allSurfacesCovered, bool ownUiVisible, bool audible) {
    // Motiva's own windows show a live preview fed by the same player.
    if (!allSurfacesCovered || ownUiVisible) {
        return PlaybackMode::Normal;
    }
    return audible ? PlaybackMode::HoldFrames : PlaybackMode::Suspended;
}

} // namespace Occlusion
