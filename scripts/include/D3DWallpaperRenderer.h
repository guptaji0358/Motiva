#pragma once

#include <QObject>
#include <QImage>
#include <QElapsedTimer>
#include <QRect>
#include <QVector>
#include <QSize>
#include <memory>
#include <atomic>
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dcomp.h>
#include "WallpaperWindow.h" // ScalingMode

namespace motiva::workspace::ambient {
struct AmbientScene;
}

// Owns the entire D3D11 + DirectComposition presentation pipeline for one
// monitor's wallpaper surface, bound to a single HWND.
//
// This object is deliberately a QObject moved to its own QThread (one per
// monitor, owned by the corresponding WallpaperWindow) rather than living
// on the GUI thread: uploading a decoded frame to a GPU texture and
// presenting it (Present() with a sync interval blocks until the next
// vblank) is real per-frame work that must never run on the thread also
// pumping mouse/keyboard input. presentFrame() is the only method meant to
// be invoked at frame rate; initialize()/resize()/shutdown() are one-shot
// or rare lifecycle calls, invoked via queued/blocking-queued
// QMetaObject::invokeMethod from the owning WallpaperWindow.
//
// Desktop-attach (SetParent/SetWindowPos into Progman) happens exactly
// once, elsewhere (WindowsDesktopWallpaper::AttachToDesktop), and is
// independent of this class: DirectComposition's CreateTargetForHwnd binds
// to the HWND itself, not to its parent, so re-parenting the HWND (which
// happens once, before first frame) does not require recreating anything
// here.
class D3DWallpaperRenderer : public QObject {
    Q_OBJECT
public:
    explicit D3DWallpaperRenderer(HWND hwnd, QObject* parent = nullptr);
    ~D3DWallpaperRenderer() override;

public slots:
    // Creates the D3D11 device, DirectComposition device/target/visual,
    // swap chain, and shader pipeline. Must be called once, on this
    // object's own thread, before presentFrame()/resize(). Returns false
    // (and logs the specific HRESULT/step that failed) if any step fails;
    // callers must not assume success.
    bool initialize(int width, int height);

    void setScalingMode(ScalingMode mode);

    // Resizes the swap chain to match a new monitor rect. Not expected to
    // be called at frame rate - only when monitor selection/arrangement
    // changes.
    void resize(int width, int height);

    // Uploads the given frame to the GPU and presents it. This is the one
    // method invoked once per decoded frame.
    void presentFrame(std::shared_ptr<const QImage> frame);

    // While occluded, frames are only remembered (no texture upload, draw or
    // Present). The swap chain keeps its last presented image, so uncovering
    // the surface never shows an empty one; the newest frame is presented as
    // soon as this is cleared.
    //
    // `clip` (surface-local, empty = everything) limits drawing to the visible
    // parts of a partly covered surface; the flip-model swap chain keeps the
    // rest (Present1 dirty rects). Any change redraws the whole surface once
    // from the current texture, so newly uncovered areas catch up at once.
    // `presentRemembered` = false when the player is about to publish a newer
    // frame: the frame remembered while covered is then not presented.
    void setOccluded(bool occluded, const QVector<QRect>& clip = {}, bool presentRemembered = true);

    // Presents the most recently presented frame again (no-op if none
    // yet). A still image only ever produces one frame, so this is what
    // keeps it on screen correctly after anything that needs a fresh
    // Present(): a scaling-mode change, a resize (ResizeBuffers discards
    // the back buffer contents), or a (re)attach that WallpaperManager
    // verifies via presentedFrameCount. For video this is only ever an
    // extra present of a frame that was already showing.
    void presentLastFrame();

    // Marks a QImage as a still image (VideoPlayer's StaticImage path).
    // When a tagged frame replaces a DIFFERENT tagged frame (playlist
    // advance, picking another image), presentFrame() crossfades from the
    // old image to the new one instead of cutting. Video/GIF frames are
    // never tagged and are always presented immediately, exactly as before.
    static void tagAsStill(QImage& image);
    static bool isTaggedStill(const QImage& image);

    // Releases every D3D11/DXGI/DirectComposition object in dependency
    // order. Must be called on this object's own thread before the thread
    // is asked to quit (COM objects must be released on the thread that
    // created them).
    void shutdown();

    // Explorer restarting destroys the old Progman, which (per documented
    // Win32 behavior) cascades to destroy our reparented child HWND too -
    // the DirectComposition target bound to that now-destroyed HWND is
    // left dangling. Call this after WallpaperWindow has created a *new*
    // native HWND to rebind the existing device/swap chain/visual/shaders/
    // textures to it, without recreating any of them.
    //
    // Deliberately void/asynchronous, not a blocking call: this can run
    // concurrently with a presentFrame() that was already mid-flight (e.g.
    // inside Present()) when Explorer destroyed the old target. A caller
    // on the GUI thread blocking on this via BlockingQueuedConnection was
    // confirmed by testing to freeze the entire application whenever that
    // race was hit - Present() can take an indeterminate amount of time to
    // return once its presentation target has been invalidated out from
    // under it. Completion is reported via rebindFinished() instead, which
    // Qt delivers back to the caller's thread as a normal queued signal.
    void rebindToWindow(HWND newHwnd);

    // Explorer's SetParent (in WindowsDesktopWallpaper::AttachToDesktop)
    // happens on a background thread, strictly after rebindToWindow's own
    // CreateTargetForHwnd/SetRoot/Commit sequence completed - i.e. after
    // this object already committed a composition target for the window
    // while it was still a top-level, unparented popup. That matches the
    // FIRST-ever attach at app startup exactly... except that at startup
    // no frames have been presented yet, whereas during Explorer-restart
    // recovery the video was actively playing right up until the old
    // window was destroyed. Re-committing once more here, after the
    // reparent into the new desktop hierarchy has actually happened,
    // costs nothing and rules out (or fixes, if it turns out to matter)
    // any DWM-side composition-tree state that specifically depends on
    // being committed post-reparent rather than only pre-reparent.
    void recommitAfterReparent();

    // M05-T03 ambient overlay hook (additive, default-off). Render-thread only: call it through a
    // queued invocation, never directly from the GUI thread.
    //   - nullptr with no overlay set: no-op. Behaviour is identical to before this hook existed.
    //   - non-null: the scene is rasterized once into a surface-sized still image (see
    //     AmbientOverlayCanvas.h). If no video frame has been presented yet, that image is presented
    //     now through presentFrame(); otherwise it is only stored (a video frame covers the surface).
    //   - nullptr after a scene was set: the overlay is dropped; whatever is on screen stays.
    // The overlay is never drawn over video frames in this version (see DECISIONS, M05-T03).
    void setAmbientOverlay(std::shared_ptr<const motiva::workspace::ambient::AmbientScene> scene);

signals:
    void rebindFinished(bool ok);

public:
    // Incremented once per successfully presented frame (Present()
    // returned S_OK or DXGI_STATUS_OCCLUDED). Atomic because it's written
    // on this object's render thread but read from the GUI thread (see
    // WallpaperWindow::presentedFrames()) purely as a "is video actually
    // still flowing" signal after Explorer-restart recovery - not for
    // synchronization of any other state.
    std::atomic<quint64> presentedFrameCount{0};
    // Workload counters (logged by WallpaperManager when occlusion changes).
    std::atomic<quint64> uploadCount{0};
    std::atomic<quint64> shadedPixels{0};

    // Diagnostics-only. Reads plain pointers that are only ever reassigned
    // on the render thread (initialize/shutdown/rebindToWindow) while this
    // may be called from the GUI thread for a one-off log line - a benign
    // race (worst case: a momentarily stale null/non-null read in a log
    // message), never used for any actual synchronization or control flow,
    // which is why it's fine to skip the queued-invoke machinery every
    // other cross-thread call in this class uses.
    bool hasValidDCompState() const { return m_dcompTarget != nullptr && m_dcompVisual != nullptr; }
    bool hasValidDevice() const;

private:
    bool createDeviceAndSwapChain(int width, int height);
    bool createShaderPipeline();
    void updateSourceTexture(const QImage& img);
    void computeUvTransform(const QSize& imgSize, float outScale[2], float outOffset[2]) const;
    void releaseSizeDependentResources();
    // Draws the current source texture (blended over m_prevSrv by
    // `mix` < 1 while a crossfade runs) and presents it.
    void drawAndPresent(float mix); // no-op while occluded
    void drawAndPresentNow(float mix);
    void onFadeTick();
    void endFade();
    void rebuildAmbientFrame(); // M05-T03: re-rasterizes m_ambientScene at the current surface size

    HWND m_hwnd;
    ScalingMode m_scalingMode = ScalingMode::Fill;
    int m_width = 0;
    int m_height = 0;
    bool m_initialized = false;
    bool m_occluded = false;
    bool m_frameNotUploaded = false; // m_lastFrame arrived while occluded
    QVector<QRect> m_clip;           // empty = whole surface
    bool m_fullRedraw = true;        // next present covers the whole buffer
    ID3D11RasterizerState* m_scissorState = nullptr;

    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;
    IDXGIDevice* m_dxgiDevice = nullptr;
    IDCompositionDevice* m_dcompDevice = nullptr;
    IDCompositionTarget* m_dcompTarget = nullptr;
    IDCompositionVisual* m_dcompVisual = nullptr;
    IDXGISwapChain1* m_swapChain = nullptr;
    ID3D11RenderTargetView* m_rtv = nullptr;

    ID3D11VertexShader* m_vertexShader = nullptr;
    ID3D11PixelShader* m_pixelShader = nullptr;
    ID3D11SamplerState* m_sampler = nullptr;
    ID3D11Buffer* m_uvTransformBuffer = nullptr;

    // Kept for presentLastFrame(); only touched on this object's thread.
    std::shared_ptr<const QImage> m_lastFrame;

    // Crossfade state (render thread only). The previous still image's
    // texture is kept alive just for the fade, then released. The fade is
    // driven by a QTimer living on this render thread - each tick is one
    // vsync-paced Present(); nothing blocks or sleeps, and the GUI thread
    // is never involved.
    ID3D11Texture2D* m_prevTexture = nullptr;
    ID3D11ShaderResourceView* m_prevSrv = nullptr;
    QSize m_prevImageSize;
    class QTimer* m_fadeTimer = nullptr;
    QElapsedTimer m_fadeClock;
    bool m_fading = false;
    quint64 m_fadeStartFrameCount = 0; // diagnostics only

    ID3D11Texture2D* m_sourceTexture = nullptr;
    ID3D11ShaderResourceView* m_sourceSrv = nullptr;
    QSize m_sourceTextureSize;

    // M05-T03 ambient overlay state (render thread only). Empty unless setAmbientOverlay() was given
    // a scene, so with no overlay none of these are touched by the presentation path.
    std::shared_ptr<const motiva::workspace::ambient::AmbientScene> m_ambientScene;
    std::shared_ptr<const QImage> m_ambientFrame; // rasterized overlay for m_ambientScene
    bool m_videoFrameSeen = false;                // a video/GIF frame (not a still image) was presented
};
