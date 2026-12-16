#include "WallpaperWindow.h"
#include "D3DWallpaperRenderer.h"
#include "WindowsDesktopWallpaper.h"
#include "StartupDiagnostics.h"
#include <QDebug>
#include <QMetaObject>
#include <QElapsedTimer>

namespace {
constexpr const wchar_t* kClassName = L"MotivaRenderWindowClass";
ATOM g_classAtom = 0;

void EnsureClassRegistered() {
    if (g_classAtom != 0) {
        return;
    }
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &WallpaperWindow::WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    // No background brush and no WM_PAINT handling: presentation happens
    // entirely through the DirectComposition visual bound to this HWND
    // (see D3DWallpaperRenderer), not through classic GDI window painting.
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClassName;
    g_classAtom = RegisterClassExW(&wc);
}
} // namespace

LRESULT CALLBACK WallpaperWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_ERASEBKGND) {
        // Nothing to erase - DirectComposition owns this window's visible
        // content. Returning 1 avoids a default background flash.
        return 1;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

HWND WallpaperWindow::createNativeWindow() {
    EnsureClassRegistered();

    // Created as an ordinary hidden top-level popup window; WallpaperManager
    // reparents it into the desktop via WindowsDesktopWallpaper before ever
    // showing it, so it's never visible in this top-level form.
    // WS_EX_NOREDIRECTIONBITMAP from the very start: this window's content
    // is presented via a DirectComposition visual (D3DWallpaperRenderer),
    // never via classic WM_PAINT/GDI, and diagnostics on this machine
    // found Progman itself carries this same extended style - see the
    // detailed rationale in WindowsDesktopWallpaper.cpp::AttachToDesktop.
    HWND hwnd = CreateWindowExW(
        WS_EX_NOREDIRECTIONBITMAP, kClassName, L"Motiva Render Surface", WS_POPUP,
        0, 0, 64, 64,
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (hwnd) {
        StartupDiagnostics::instance().mark("wallpaperHwndCreated");
    }
    return hwnd;
}

WallpaperWindow::WallpaperWindow(VideoPlayer* player, QObject* parent)
    : QObject(parent), m_player(player) {
    m_hwnd = createNativeWindow();

    // The renderer must have no parent when moved to another thread (Qt
    // requirement for moveToThread), and must live on its own thread so
    // that per-frame GPU upload + Present() (which blocks on vblank)
    // never runs on the GUI thread.
    m_renderer = new D3DWallpaperRenderer(m_hwnd);
    m_renderer->moveToThread(&m_renderThread);
    m_renderThread.start();

    // Qt automatically delivers this as a queued call on m_renderThread
    // since sender (VideoPlayer, GUI thread) and receiver (m_renderer,
    // render thread) live on different threads - no manual marshaling
    // needed, and this is the ONLY thing that runs at frame rate.
    connect(m_player, &VideoPlayer::frameReady, m_renderer, &D3DWallpaperRenderer::presentFrame);
    // Delivered back via a queued connection (render thread -> GUI
    // thread), continuing recoverFromExplorerRestart() without ever
    // blocking either thread on the other.
    connect(m_renderer, &D3DWallpaperRenderer::rebindFinished, this, &WallpaperWindow::onRebindFinished);
}

WallpaperWindow::~WallpaperWindow() {
    if (m_renderer) {
        // Must run ON the render thread (COM objects release on the
        // thread that created them) and must complete BEFORE the thread
        // is asked to quit.
        QMetaObject::invokeMethod(m_renderer, "shutdown", Qt::BlockingQueuedConnection);
        m_renderThread.quit();
        m_renderThread.wait();
        delete m_renderer;
        m_renderer = nullptr;
    }
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
}

void WallpaperWindow::setScalingMode(ScalingMode mode) {
    m_scalingMode = mode;
    if (m_renderer) {
        QMetaObject::invokeMethod(m_renderer, "setScalingMode", Qt::QueuedConnection,
                                   Q_ARG(ScalingMode, mode));
    }
}

void WallpaperWindow::setMonitorRect(const QRect& rect) {
    const bool sizeChanged = (rect.width() != m_monitorRect.width() || rect.height() != m_monitorRect.height());
    m_monitorRect = rect;
    if (!m_hwnd) {
        return;
    }
    SetWindowPos(m_hwnd, nullptr, rect.x(), rect.y(), rect.width(), rect.height(),
                 SWP_NOZORDER | SWP_NOACTIVATE);

    if (!m_rendererReady) {
        QElapsedTimer t;
        t.start();
        bool ok = false;
        QMetaObject::invokeMethod(m_renderer, "initialize", Qt::BlockingQueuedConnection,
                                   Q_RETURN_ARG(bool, ok),
                                   Q_ARG(int, rect.width()), Q_ARG(int, rect.height()));
        qInfo() << "[DComp] D3D/DirectComposition initialize() took" << t.elapsed()
                << "ms, ok=" << ok;
        m_rendererReady = ok;
        if (!ok) {
            qWarning() << "[WallpaperWindow] D3D renderer failed to initialize - "
                           "this monitor's wallpaper surface will not present any frames "
                           "(see preceding D3DWallpaperRenderer log lines for the exact HRESULT/step).";
        } else {
            QMetaObject::invokeMethod(m_renderer, "setScalingMode", Qt::QueuedConnection,
                                       Q_ARG(ScalingMode, m_scalingMode));
            // M05-T04: the renderer ignores overlays before initialize(), so re-send a scene that
            // arrived earlier. Nothing is sent when no scene was delivered (default).
            if (m_ambientScene) {
                auto scene = m_ambientScene;
                QMetaObject::invokeMethod(m_renderer, [r = m_renderer, scene] {
                    r->setAmbientOverlay(scene);
                }, Qt::QueuedConnection);
            }
        }
    } else if (sizeChanged) {
        QMetaObject::invokeMethod(m_renderer, "resize", Qt::QueuedConnection,
                                   Q_ARG(int, rect.width()), Q_ARG(int, rect.height()));
    }
}

void WallpaperWindow::recoverFromExplorerRestart() {
    // Unconditionally destroy-and-recreate rather than branching on
    // IsWindow(m_hwnd): a destroyed HWND's numeric value can be reused by
    // one of the many new windows Explorer creates within the next moment
    // during its own restart, so IsWindow() returning true here would not
    // reliably mean "our window survived" - it could just as easily mean
    // some unrelated Explorer-owned window now happens to hold the same
    // value, and code that trusted it would silently reattach the wrong
    // window while our real DirectComposition target stayed bound to a
    // dangling reference. Explicitly destroying first removes that whole
    // class of ambiguity.
    if (IsWindow(m_hwnd)) {
        DestroyWindow(m_hwnd);
    }
    qInfo() << "[Wallpaper] Old wallpaper hwnd invalidated by Explorer's restart - creating a new one.";
    m_hwnd = createNativeWindow();
    if (!m_hwnd) {
        qWarning() << "[Wallpaper] Failed to create a replacement native window.";
        return;
    }
    // Re-apply the geometry the window is supposed to have - a fresh HWND
    // starts at the placeholder 64x64 size from createNativeWindow().
    if (!m_monitorRect.isNull()) {
        SetWindowPos(m_hwnd, nullptr, m_monitorRect.x(), m_monitorRect.y(),
                     m_monitorRect.width(), m_monitorRect.height(), SWP_NOZORDER | SWP_NOACTIVATE);
    }

    // Non-blocking: onRebindFinished (delivered back via a queued
    // connection) continues the sequence. Never wait here for the render
    // thread - it may still be finishing a presentFrame() call that was
    // already in flight against the old (now-destroyed) target when
    // Explorer tore it down, and blocking the GUI thread on that was
    // confirmed by testing to freeze the whole application.
    QMetaObject::invokeMethod(m_renderer, "rebindToWindow", Qt::QueuedConnection, Q_ARG(HWND, m_hwnd));
}

void WallpaperWindow::onRebindFinished(bool ok) {
    if (!ok) {
        qWarning() << "[Wallpaper] Failed to rebind DirectComposition target to the new window.";
        emit readyForReattach(false);
        return;
    }
    qInfo() << "[Wallpaper] DComp target rebound - native side ready; "
                "handing off to WallpaperManager's async attach.";
    // Actually reparenting into the new desktop hierarchy (SetParent into
    // Progman/WorkerW) is NOT done here - see the readyForReattach comment
    // in the header. WallpaperManager owns the one and only path that
    // calls WindowsDesktopWallpaper::AttachToDesktop().
    emit readyForReattach(true);
}

quint64 WallpaperWindow::presentedFrames() const {
    return m_renderer ? m_renderer->presentedFrameCount.load(std::memory_order_relaxed) : 0;
}

bool WallpaperWindow::rendererHasValidDCompState() const {
    return m_renderer && m_renderer->hasValidDCompState();
}

bool WallpaperWindow::rendererHasValidDevice() const {
    return m_renderer && m_renderer->hasValidDevice();
}

void WallpaperWindow::notifyAttachedToDesktop() {
    if (m_renderer) {
        QMetaObject::invokeMethod(m_renderer, "recommitAfterReparent", Qt::QueuedConnection);
    }
}

void WallpaperWindow::presentLastFrame() {
    if (m_renderer) {
        QMetaObject::invokeMethod(m_renderer, "presentLastFrame", Qt::QueuedConnection);
    }
}

void WallpaperWindow::setAmbientMonitorId(std::string monitorId) {
    m_ambientMonitorId = std::move(monitorId);
}

void WallpaperWindow::setScene(const motiva::workspace::ambient::AmbientScene& scene) {
    if (m_ambientMonitorId.empty() || scene.monitorId != m_ambientMonitorId) {
        return;
    }
    m_ambientScene = std::make_shared<const motiva::workspace::ambient::AmbientScene>(scene);
    if (m_renderer) {
        auto shared = m_ambientScene;
        QMetaObject::invokeMethod(m_renderer, [r = m_renderer, shared] {
            r->setAmbientOverlay(shared);
        }, Qt::QueuedConnection);
    }
}

void WallpaperWindow::removeScene(const std::string& monitorId) {
    if (m_ambientMonitorId.empty() || monitorId != m_ambientMonitorId) {
        return;
    }
    if (!m_ambientScene) {
        return; // nothing was ever delivered: no renderer call, identical to today
    }
    m_ambientScene.reset();
    if (m_renderer) {
        QMetaObject::invokeMethod(m_renderer, [r = m_renderer] {
            r->setAmbientOverlay(nullptr);
        }, Qt::QueuedConnection);
    }
}

void WallpaperWindow::setOccluded(bool occluded, const QVector<QRect>& clip, bool presentRemembered) {
    if (m_renderer && (occluded != m_occluded || clip != m_clip)) {
        m_occluded = occluded;
        m_clip = clip;
        QMetaObject::invokeMethod(m_renderer, [r = m_renderer, occluded, clip, presentRemembered] {
            r->setOccluded(occluded, clip, presentRemembered);
        }, Qt::QueuedConnection);
    }
}

quint64 WallpaperWindow::textureUploads() const {
    return m_renderer ? m_renderer->uploadCount.load(std::memory_order_relaxed) : 0;
}

quint64 WallpaperWindow::shadedPixels() const {
    return m_renderer ? m_renderer->shadedPixels.load(std::memory_order_relaxed) : 0;
}

QRect WallpaperWindow::surfaceScreenRect() const {
    // Read live: once attached, the window origin is where the composition
    // visual starts, and the swap chain is the monitor's size.
    RECT r{};
    if (!m_hwnd || !GetWindowRect(m_hwnd, &r)) {
        return QRect();
    }
    return QRect(QPoint(r.left, r.top), m_monitorRect.size());
}

void WallpaperWindow::hideNative() {
    if (m_hwnd) {
        ShowWindow(m_hwnd, SW_HIDE);
    }
}
