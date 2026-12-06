#pragma once

#include <QElapsedTimer>
#include <QImage>
#include <QObject>
#include <QTimer>
#include <QWidget>
#include <vector>
#include "BinaryRainConfig.h"
#include "BinaryRainEngine.h"

class WallpaperManager;
class SettingsManager;
class CleanupManager;
class GlCanvas;
class GlPanel;
class GlLabel;
class GlButton;
class GlSlider;
class GlToggle;
class GlPreview;
class GlScrollBar;
class GlItem;

// Drives a private BinaryRainEngine (the same renderer the wallpaper uses) at
// a fixed 960x540 (half of 1080p, so glyph cells match the wallpaper) and
// emits frames for the window's GlPreview. Owns no configuration: the window
// pushes params in through setParams().
class BinaryRainPreview : public QObject {
    Q_OBJECT
public:
    explicit BinaryRainPreview(QObject* parent = nullptr);
    void setParams(const BinaryRain::Params& params);
    // Simulates only while both are true; otherwise frozen on the last frame.
    void setAnimated(bool on);
    void setWindowVisible(bool on);

signals:
    void frameReady(const QImage& frame);

private:
    void tick();
    void updateTimer();
    void renderFrame();

    BinaryRainEngine m_engine;
    QImage m_frame;
    QTimer m_timer;
    QElapsedTimer m_clock;
    bool m_animated = true;
    bool m_visible = false;
};

// Binary Rain as its own standalone window (header "Binary Rain" button /
// tray): a top-level QWidget (not a QDialog) hosting the app's GL toolkit
// (GlCanvas), so it matches Settings and the main window exactly. Live
// preview on the left; preset choice, appearance and animation sliders on the
// right. Edits apply to the live player at once, drive the preview and are
// persisted in SettingsManager (`binaryRain/*`). The single configuration
// lives in m_config (BinaryRain::Config); every control reflects it and
// writes through it. Closes with the title-strip X, Close button or Esc.
class BinaryRainWindow : public QWidget {
    Q_OBJECT
public:
    BinaryRainWindow(WallpaperManager* manager, SettingsManager* settings, CleanupManager* cleanup,
                     QWidget* parent = nullptr);

    // Loads the persisted config into the controls, preview and live player.
    // Call once at startup and after Cleanup & Reset rewrote the preferences.
    void restoreFromSettings();

protected:
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

signals:
    // "Use as Wallpaper" was clicked: MainWindow loads the procedural source.
    void binaryRainRequested();

private:
    void buildUi();
    void layoutGl(const QSizeF& size);
    void scrollBy(qreal dy);
    void onPresetClicked(int index);
    void onSliderChanged(BinaryRain::Param param, int value);
    void onReset();
    void applyConfig(bool persist);
    void syncControls();

    // One scrolling row: a full-width item, or two half-width items (b set).
    struct Row {
        GlItem* a;
        GlItem* b;
        qreal height;
    };

    WallpaperManager* m_manager;
    SettingsManager* m_settings;
    BinaryRain::Config m_config;
    std::vector<Row> m_rows;
    qreal m_scrollY = 0;

    BinaryRainPreview* m_previewSource = nullptr;
    GlCanvas* m_canvas = nullptr;
    GlPanel* m_titlePanel = nullptr;
    GlPanel* m_previewPanel = nullptr;
    GlPanel* m_controlsPanel = nullptr;
    GlLabel* m_titleLabel = nullptr;
    GlLabel* m_subtitleLabel = nullptr;
    GlButton* m_closeButton = nullptr;
    GlButton* m_resetButton = nullptr;
    GlButton* m_footerClose = nullptr;
    GlButton* m_useButton = nullptr;
    GlPreview* m_preview = nullptr;
    GlToggle* m_animateToggle = nullptr;
    GlScrollBar* m_scrollBar = nullptr;
    GlButton* m_presetButtons[BinaryRain::kPresetCount] = {};
    GlSlider* m_sliders[BinaryRain::kParamCount] = {};
};
