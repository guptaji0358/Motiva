#include "BinaryRainWindow.h"
#include "CleanupManager.h"
#include "GlUi.h"
#include "SettingsManager.h"
#include "VideoPlayer.h"
#include "WallpaperManager.h"

#include <QIcon>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <algorithm>

namespace {
// Fixed 16:9 simulation size: half of 1080p, so the glyph cell size matches
// what the wallpaper shows (charSize scales with frame height).
constexpr QSize kPreviewFrame{960, 540};
} // namespace

// ------------------------------------------------------- preview source

BinaryRainPreview::BinaryRainPreview(QObject* parent) : QObject(parent) {
    m_engine.seed(0xB1A5E);
    m_engine.resize(kPreviewFrame);
    m_frame = QImage(kPreviewFrame, QImage::Format_RGB32);
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &BinaryRainPreview::tick);
}

void BinaryRainPreview::setParams(const BinaryRain::Params& params) {
    m_engine.setParams(params);
    if (!m_timer.isActive()) {
        renderFrame(); // frozen or hidden: still show the change
    }
}

void BinaryRainPreview::setAnimated(bool on) {
    m_animated = on;
    updateTimer();
}

void BinaryRainPreview::setWindowVisible(bool on) {
    m_visible = on;
    updateTimer();
}

void BinaryRainPreview::updateTimer() {
    if (m_animated && m_visible) {
        if (!m_timer.isActive()) {
            m_clock.restart();
            m_timer.start();
        }
    } else {
        m_timer.stop();
    }
}

void BinaryRainPreview::tick() {
    m_engine.advance(m_clock.restart() / 1000.0);
    renderFrame();
}

void BinaryRainPreview::renderFrame() {
    m_engine.render(m_frame);
    emit frameReady(m_frame);
}

// ----------------------------------------------------------------- window

BinaryRainWindow::BinaryRainWindow(WallpaperManager* manager, SettingsManager* settings, CleanupManager* cleanup,
                                   QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint), m_manager(manager), m_settings(settings) {
    setWindowTitle(tr("Binary Rain"));
    setWindowIcon(QIcon(QStringLiteral(":/nav/binary-rain.svg")));
    m_previewSource = new BinaryRainPreview(this);
    buildUi();
    connect(m_previewSource, &BinaryRainPreview::frameReady, this,
            [this](const QImage& f) { m_preview->setImage(f); });
    // Cleanup & Reset rewrites preferences underneath an open window.
    connect(cleanup, &CleanupManager::preferencesChanged, this, &BinaryRainWindow::restoreFromSettings);
    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, &QWidget::close);
    resize(1000, 640);
    setMinimumSize(700, 460);
}

void BinaryRainWindow::buildUi() {
    auto* box = new QVBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    m_canvas = new GlCanvas(this);
    box->addWidget(m_canvas);
    m_canvas->setAccessibleName(tr("Binary Rain"));
    m_canvas->setLayoutCallback([this](const QSizeF& s) { layoutGl(s); });
    m_canvas->setWheelCallback([this](int delta, const QPointF& pos) {
        if (m_controlsPanel && m_controlsPanel->rect().contains(pos)) {
            scrollBy(-delta / 120.0 * 64.0);
        }
    });

    // Panels first so every control paints above them.
    m_titlePanel = new GlPanel(m_canvas);
    m_titlePanel->setBlock(GlPanel::Block::Accent);
    m_titlePanel->setRadiusPx(16);
    m_previewPanel = new GlPanel(m_canvas);
    m_previewPanel->setRadiusPx(20);
    m_controlsPanel = new GlPanel(m_canvas);
    m_controlsPanel->setRadiusPx(20);

    m_titleLabel = new GlLabel(m_canvas);
    m_titleLabel->setText(tr("Binary Rain"));
    m_titleLabel->setPointSize(14);
    m_titleLabel->setBold(true);
    m_subtitleLabel = new GlLabel(m_canvas);
    m_subtitleLabel->setText(tr("Generated wallpaper"));
    m_subtitleLabel->setPointSize(7.5);
    m_subtitleLabel->setBold(true);
    m_subtitleLabel->setCaps(true);
    m_subtitleLabel->setTone(GlLabel::Tone::Dim);
    m_closeButton = new GlButton(m_canvas, GlButton::Kind::Close);
    m_closeButton->setToolTip(tr("Close"));
    connect(m_closeButton, &GlButton::clicked, this, &QWidget::close);

    // Left: live preview + pause toggle.
    m_preview = new GlPreview(m_canvas);
    m_preview->setShowDropZone(false);
    m_preview->setAspect(16.0 / 9.0);
    m_animateToggle = new GlToggle(m_canvas);
    m_animateToggle->setText(tr("Animate preview"));
    m_animateToggle->setToolTip(tr("Freeze the preview. The wallpaper is not affected."));
    m_animateToggle->setChecked(true);
    connect(m_animateToggle, &GlToggle::toggled, m_previewSource, &BinaryRainPreview::setAnimated);

    // Right: scrolling rows.
    const auto section = [this](const QString& text) {
        auto* l = new GlLabel(m_canvas);
        l->setText(text);
        l->setCaps(true);
        l->setBold(true);
        l->setPointSize(8.5);
        l->setTone(GlLabel::Tone::Accent);
        l->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
        m_rows.push_back({l, nullptr, 46});
    };
    const auto slider = [this](BinaryRain::Param param) {
        const int i = static_cast<int>(param);
        auto* v = new GlSlider(m_canvas);
        v->setText(BinaryRain::paramLabel(param));
        v->setRange(BinaryRain::rangeOf(param).min, BinaryRain::rangeOf(param).max);
        m_sliders[i] = v;
        m_rows.push_back({v, nullptr, 54});
        connect(v, &GlSlider::valueChanged, this, [this, param](int value) { onSliderChanged(param, value); });
    };

    // Presets are a mutually exclusive choice: selectable Tab buttons, the
    // toolkit's exclusive-selection control. Custom is a state (any slider
    // edit selects it), so it is shown but disabled as a click target.
    section(tr("Preset"));
    for (int i = 0; i < BinaryRain::kPresetCount; ++i) {
        auto* b = new GlButton(m_canvas, GlButton::Kind::Tab);
        b->setText(BinaryRain::presetName(static_cast<BinaryRain::Preset>(i)));
        b->setAlignLeft(true);
        m_presetButtons[i] = b;
        if (i == static_cast<int>(BinaryRain::Preset::Custom)) {
            b->setEnabled(false);
        } else {
            connect(b, &GlButton::clicked, this, [this, i] { onPresetClicked(i); });
        }
    }
    for (int i = 0; i < BinaryRain::kPresetCount; i += 2) {
        m_rows.push_back({m_presetButtons[i], m_presetButtons[i + 1], 44});
    }
    section(tr("Appearance"));
    slider(BinaryRain::Param::CharSize);
    slider(BinaryRain::Param::Brightness);
    slider(BinaryRain::Param::Glow);
    slider(BinaryRain::Param::BackgroundDarkness);
    section(tr("Animation"));
    slider(BinaryRain::Param::Speed);
    slider(BinaryRain::Param::Density);

    m_scrollBar = new GlScrollBar(m_canvas);
    connect(m_scrollBar, &GlScrollBar::offsetChanged, this, [this](qreal y) {
        m_scrollY = y;
        m_canvas->relayout();
    });

    // Footer.
    m_resetButton = new GlButton(m_canvas, GlButton::Kind::Secondary);
    m_resetButton->setText(tr("Reset to Defaults"));
    m_resetButton->setIcon(QIcon(QStringLiteral(":/nav/reset.svg")));
    m_resetButton->setToolTip(tr("Restore the Classic Matrix preset"));
    connect(m_resetButton, &GlButton::clicked, this, &BinaryRainWindow::onReset);
    m_footerClose = new GlButton(m_canvas, GlButton::Kind::Secondary);
    m_footerClose->setText(tr("Close"));
    connect(m_footerClose, &GlButton::clicked, this, &QWidget::close);
    m_useButton = new GlButton(m_canvas, GlButton::Kind::Primary);
    m_useButton->setText(tr("Use as Wallpaper"));
    m_useButton->setIcon(QIcon(QStringLiteral(":/nav/binary-rain.svg")));
    m_useButton->setToolTip(tr("Generated live, no video file: load Binary Rain as the current wallpaper source"));
    connect(m_useButton, &GlButton::clicked, this, &BinaryRainWindow::binaryRainRequested);
}

void BinaryRainWindow::scrollBy(qreal dy) {
    m_scrollY += dy;
    m_canvas->relayout();
}

void BinaryRainWindow::layoutGl(const QSizeF& size) {
    if (!m_scrollBar || !m_useButton) {
        return;
    }
    const qreal W = size.width(), H = size.height();
    const qreal m = 12;

    const QRectF strip(m, m, W - 2 * m, 46);
    m_titlePanel->setRect(strip);
    m_titleLabel->setRect(QRectF(strip.left() + 20, strip.top() + 5, 240, 24));
    m_subtitleLabel->setRect(QRectF(strip.left() + 20, strip.top() + 27, 240, 14));
    m_closeButton->setRect(QRectF(strip.right() - 10 - 36, strip.top() + 8, 36, 30));

    // Footer: Reset on the left, Close + primary action on the right.
    const qreal footerH = 54;
    const QRectF footer(m, H - m - footerH, W - 2 * m, footerH);
    m_resetButton->setRect(QRectF(footer.left(), footer.top() + 10, 170, 36));
    m_useButton->setRect(QRectF(footer.right() - 190, footer.top() + 10, 190, 36));
    m_footerClose->setRect(QRectF(footer.right() - 190 - 10 - 110, footer.top() + 10, 110, 36));

    // Two columns: preview (left, wider) | controls (right, min 330 px).
    const qreal top = strip.bottom() + 10;
    const qreal bodyH = footer.top() - 10 - top;
    const qreal gap = 10;
    const qreal ctrlW = std::clamp<qreal>((W - 2 * m - gap) * 0.42, 330, 460);
    const QRectF previewCol(m, top, W - 2 * m - gap - ctrlW, bodyH);
    const QRectF ctrlCol(previewCol.right() + gap, top, ctrlW, bodyH);
    m_previewPanel->setRect(previewCol);
    m_controlsPanel->setRect(ctrlCol);

    const qreal toggleH = 40;
    m_preview->setRect(QRectF(previewCol.left() + 14, previewCol.top() + 14, previewCol.width() - 28,
                              previewCol.height() - 28 - toggleH));
    m_animateToggle->setRect(QRectF(previewCol.left() + 18, previewCol.bottom() - 14 - toggleH + 4,
                                    previewCol.width() - 36, toggleH - 8));

    // Scrolling viewport inside the controls panel. Clamp the offset BEFORE
    // placing rows so the rows never sit at a stale offset.
    const QRectF vp(ctrlCol.left() + 18, ctrlCol.top() + 12, ctrlCol.width() - 36 - 10, ctrlCol.height() - 24);
    qreal measuredH = 6;
    for (const Row& row : m_rows) {
        measuredH += row.height;
    }
    m_scrollY = std::clamp<qreal>(m_scrollY, 0, std::max<qreal>(0, measuredH - vp.height()));
    qreal y = vp.top() - m_scrollY;
    for (Row& row : m_rows) {
        const QRectF r(vp.left(), y, vp.width(), row.height);
        const bool vis = r.intersects(vp);
        row.a->setClip(vp);
        row.a->setVisible(vis);
        if (row.b) { // two half-width items (preset buttons)
            const qreal half = (r.width() - 8) / 2;
            row.a->setRect(QRectF(r.left(), r.top() + 3, half, r.height() - 6));
            row.b->setClip(vp);
            row.b->setVisible(vis);
            row.b->setRect(QRectF(r.left() + half + 8, r.top() + 3, half, r.height() - 6));
        } else {
            row.a->setRect(r);
        }
        y += row.height;
    }
    m_scrollBar->setRect(QRectF(vp.right() + 4, vp.top(), 8, vp.height()));
    m_scrollBar->setMetrics(vp.height(), measuredH, m_scrollY);
    m_scrollBar->setVisible(measuredH > vp.height());
}

bool BinaryRainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result) {
    if (eventType == "windows_generic_MSG" && m_titlePanel &&
        GlUi::handleFrameHitTest(this, m_canvas, m_titlePanel->rect(), message, result)) {
        return true;
    }
    return QWidget::nativeEvent(eventType, message, result);
}

void BinaryRainWindow::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    GlUi::applyRoundedCorners(this);
    m_previewSource->setWindowVisible(true);
}

void BinaryRainWindow::hideEvent(QHideEvent* event) {
    QWidget::hideEvent(event);
    m_previewSource->setWindowVisible(false); // no simulation while closed
}

void BinaryRainWindow::restoreFromSettings() {
    m_config = m_settings->binaryRainConfig();
    syncControls();
    applyConfig(false);
}

void BinaryRainWindow::syncControls() {
    // Reflecting state must not re-enter the edit handlers (which would turn
    // a preset into Custom).
    for (int i = 0; i < BinaryRain::kPresetCount; ++i) {
        m_presetButtons[i]->setSelected(i == static_cast<int>(m_config.preset));
    }
    for (int i = 0; i < BinaryRain::kParamCount; ++i) {
        QSignalBlocker block(m_sliders[i]);
        m_sliders[i]->setValue(m_config.params.get(static_cast<BinaryRain::Param>(i)));
    }
}

void BinaryRainWindow::applyConfig(bool persist) {
    m_config.validate();
    m_manager->player()->setBinaryRainConfig(m_config);
    m_previewSource->setParams(m_config.params);
    if (persist) {
        m_settings->setBinaryRainConfig(m_config);
    }
}

void BinaryRainWindow::onPresetClicked(int index) {
    if (index < 0 || index >= BinaryRain::kPresetCount) {
        return;
    }
    m_config.applyPreset(static_cast<BinaryRain::Preset>(index));
    syncControls();
    applyConfig(true);
}

void BinaryRainWindow::onSliderChanged(BinaryRain::Param param, int value) {
    if (!m_config.setParam(param, value)) {
        return;
    }
    syncControls(); // "Custom" is now the selected preset
    applyConfig(true);
}

void BinaryRainWindow::onReset() {
    m_config.resetToDefaults();
    syncControls();
    applyConfig(true);
}
