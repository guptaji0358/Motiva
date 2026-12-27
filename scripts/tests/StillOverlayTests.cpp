#include <QtTest>

#include <windows.h>

#include <memory>

#include "D3DWallpaperRenderer.h"
#include "workspace/ambient/AmbientSceneEngine.h"

// M04-T08 scenario 2 follow-up: an ambient overlay set after a still image has been shown must be
// presented on its own. D3DWallpaperRenderer::setAmbientOverlay() only presents when
// !m_videoFrameSeen, and presentFrame() sets that flag for any non-overlay frame, so a still
// image suppresses the overlay. The still path is the defect under test: it is marked as an
// expected failure until the fix lands, so an unexpected pass is reported as XPASS.
//
// Uses a hidden, never-shown window and a real D3D11/DirectComposition device. Skips when the
// device cannot be created (no GPU / remote session). Does not touch any wallpaper or registry.
class StillOverlayTests : public QObject {
    Q_OBJECT

private:
    static HWND makeHiddenWindow() {
        return CreateWindowExW(0, L"STATIC", L"MotivaStillOverlayTest", WS_POPUP,
                               0, 0, 64, 64, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    }

    static std::shared_ptr<const motiva::workspace::ambient::AmbientScene> makeScene() {
        using namespace motiva::workspace::ambient;
        auto scene = std::make_shared<AmbientScene>();
        scene->monitorId = "test";
        scene->widthPx = 64;
        scene->heightPx = 64;
        scene->hasViewport = true;
        scene->visible = motiva::workspace::viewport::ViewRect{0.0, 0.0, 64.0, 64.0};
        AmbientRegion region;
        region.id = 1;
        region.label = "test";
        region.outline = PixelRect{10, 10, 20, 20};
        scene->regions.push_back(region);
        return scene;
    }

private slots:
    void overlayPresentedAfterStillImage() {
        HWND hwnd = makeHiddenWindow();
        if (!hwnd) {
            QSKIP("could not create the hidden test window");
        }
        D3DWallpaperRenderer renderer(hwnd);
        if (!renderer.initialize(64, 64)) {
            DestroyWindow(hwnd);
            QSKIP("D3D11/DirectComposition device not available on this machine");
        }

        QImage still(64, 64, QImage::Format_ARGB32_Premultiplied);
        still.fill(Qt::red);
        D3DWallpaperRenderer::tagAsStill(still);
        renderer.presentFrame(std::make_shared<const QImage>(still));
        const quint64 beforeOverlay = renderer.presentedFrameCount.load();
        QVERIFY2(beforeOverlay >= 1, "the still image was not presented");

        renderer.setAmbientOverlay(makeScene());
        const quint64 afterOverlay = renderer.presentedFrameCount.load();
        qInfo() << "presentedFrameCount before overlay:" << beforeOverlay
                << "after overlay:" << afterOverlay;

        QEXPECT_FAIL("", "Known defect: a still frame sets m_videoFrameSeen, so the overlay is stored but not presented (D3DWallpaperRenderer.cpp:468).", Continue);
        QVERIFY2(afterOverlay > beforeOverlay, "the overlay was not presented after a still image");

        renderer.shutdown();
        DestroyWindow(hwnd);
    }

    // Control: with no prior frame the overlay is presented on its own (this path works today).
    void overlayPresentedWithoutPriorFrame() {
        HWND hwnd = makeHiddenWindow();
        if (!hwnd) {
            QSKIP("could not create the hidden test window");
        }
        D3DWallpaperRenderer renderer(hwnd);
        if (!renderer.initialize(64, 64)) {
            DestroyWindow(hwnd);
            QSKIP("D3D11/DirectComposition device not available on this machine");
        }
        const quint64 before = renderer.presentedFrameCount.load();
        renderer.setAmbientOverlay(makeScene());
        QVERIFY2(renderer.presentedFrameCount.load() > before,
                 "the overlay was not presented when no video or still frame had been shown");
        renderer.shutdown();
        DestroyWindow(hwnd);
    }
};

QTEST_MAIN(StillOverlayTests)
#include "StillOverlayTests.moc"
