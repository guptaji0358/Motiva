// Benchmark host: runs the REAL WallpaperManager/VideoPlayer/D3D renderer/
// OcclusionMonitor without MainWindow, so no Motiva setting, playlist library
// or single-instance lock is touched (application name "MotivaBench").
// Driven by scripts/bench/run_benchmarks.py: commands on stdin, one JSON
// object per line on stdout, Qt log on stderr.
//
// Commands: fast | slow | probe <n> | quit    (stdin EOF = quit)
// Timestamps "t" are QueryPerformanceCounter nanoseconds (same clock as
// Python's time.perf_counter_ns on Windows; the runner checks this).
#include <QApplication>
#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaPlayer>
#include <QTimer>
#include <QVideoSink>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>
#include <windows.h>

// Read-only access to internal counters without adding instrumentation to the
// production classes. Every Qt/std header is already included above.
#define private public
#include "WallpaperManager.h"
#include "D3DWallpaperRenderer.h"
#undef private

namespace {

qint64 qpcNs() {
    static const qint64 freq = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f.QuadPart; }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (c.QuadPart / freq) * 1000000000LL + (c.QuadPart % freq) * 1000000000LL / freq;
}

void emitJson(QJsonObject o) {
    o["t"] = static_cast<double>(qpcNs());
    const QByteArray line = QJsonDocument(o).toJson(QJsonDocument::Compact);
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

void logHandler(QtMsgType, const QMessageLogContext&, const QString& msg) {
    const QByteArray b = msg.toUtf8();
    std::fprintf(stderr, "%lld %s\n", static_cast<long long>(qpcNs()), b.constData());
    std::fflush(stderr);
}

} // namespace

int main(int argc, char** argv) {
    qInstallMessageHandler(logHandler);
    QApplication app(argc, argv);
    app.setApplicationName("MotivaBench");
    app.setOrganizationName("MotivaBench");
    app.setQuitOnLastWindowClosed(false);
    const QStringList args = app.arguments();
    if (args.size() < 4) {
        std::fprintf(stderr, "usage: bench_host <video> <muted 0|1> <volume 0-100>\n");
        return 2;
    }

    WallpaperManager manager;
    manager.setLooping(true);
    manager.setMuted(args[2] == "1");
    manager.setVolume(args[3].toInt());

    quint64 decoded = 0;
    int occlusionChanges = 0;
    int frameW = 0, frameH = 0, handleType = -1;
    QObject::connect(&manager.player()->m_sink, &QVideoSink::videoFrameChanged, &app, [&](const QVideoFrame& f) {
        if (f.isValid()) {
            ++decoded;
            frameW = f.width();
            frameH = f.height();
            handleType = static_cast<int>(f.handleType());
        }
    });
    QObject::connect(&manager.m_occlusion, &OcclusionMonitor::stateChanged, &app, [&] { ++occlusionChanges; });

    auto counters = [&](const char* type) {
        quint64 presents = 0, uploads = 0, shaded = 0;
        for (auto& w : manager.m_windows) {
            presents += w->presentedFrames();
            uploads += w->textureUploads();
            shaded += w->shadedPixels();
        }
        VideoPlayer* p = manager.player();
        const auto& state = manager.m_occlusion.state();
        int covered = 0, clipRects = 0;
        for (bool c : state.covered) covered += c ? 1 : 0;
        for (const auto& c : state.clip) clipRects += c.size();
        QJsonObject o;
        o["type"] = type;
        o["decoded"] = static_cast<double>(decoded);
        o["conversions"] = static_cast<double>(p->conversionCount());
        o["presents"] = static_cast<double>(presents);
        o["uploads"] = static_cast<double>(uploads);
        o["shadedPixels"] = static_cast<double>(shaded);
        o["occlusionRunning"] = manager.m_occlusion.isRunning();
        o["covered"] = covered;
        o["clipRects"] = clipRects;
        o["occlusionChanges"] = occlusionChanges;
        o["playbackMode"] = static_cast<int>(p->occlusionMode());
        o["decoderPlaying"] = p->m_player.playbackState() == QMediaPlayer::PlayingState;
        o["positionMs"] = static_cast<double>(p->m_player.position());
        return o;
    };

    QTimer sampler;
    sampler.setTimerType(Qt::PreciseTimer);
    bool fast = false;
    quint64 lastPresents = 0;
    int lastCovered = -1, lastClip = -1;
    QObject::connect(&sampler, &QTimer::timeout, &app, [&] {
        QJsonObject o = counters(fast ? "fast" : "sample");
        if (fast) { // only changes, so the pipe is not flooded
            const quint64 presents = static_cast<quint64>(o["presents"].toDouble());
            const int covered = o["covered"].toInt(), clip = o["clipRects"].toInt();
            if (presents == lastPresents && covered == lastCovered && clip == lastClip) return;
            lastPresents = presents;
            lastCovered = covered;
            lastClip = clip;
        }
        emitJson(o);
    });

    QObject::connect(&manager, &WallpaperManager::errorOccurred, &app, [](const QString& m) {
        emitJson({{"type", "error"}, {"message", m}});
    });
    bool ready = false;
    QObject::connect(&manager, &WallpaperManager::wallpaperVerified, &app, [&] {
        if (ready) return;
        ready = true;
        QJsonObject o;
        o["type"] = "ready";
        o["frameWidth"] = frameW;
        o["frameHeight"] = frameH;
        o["frameHandleType"] = handleType;
        const auto meta = VideoPlayer::describeMetadata(manager.player()->m_player.metaData());
        o["videoWidth"] = meta.width;
        o["videoHeight"] = meta.height;
        o["videoFps"] = meta.fps;
        o["codec"] = meta.codec;
        QJsonArray surfaces;
        for (auto& w : manager.m_windows) {
            const QRect r = w->surfaceScreenRect();
            surfaces.append(QJsonArray{r.x(), r.y(), r.width(), r.height()});
        }
        o["surfaces"] = surfaces;
        o["occlusionDisabled"] = qEnvironmentVariableIsSet("MOTIVA_NO_OCCLUSION");
        o["regionClipDisabled"] = qEnvironmentVariableIsSet("MOTIVA_NO_REGION_CLIP");
        emitJson(o);
        sampler.start(100);
    });

    auto handle = [&](const QString& cmd) {
        if (cmd == "fast" || cmd == "slow") {
            fast = cmd == "fast";
            lastCovered = -1;
            sampler.start(fast ? 2 : 100);
            emitJson({{"type", "ack"}, {"cmd", cmd}});
        } else if (cmd.startsWith("probe ")) {
            // Cost of one occlusion evaluation against the current window layout.
            const int n = qBound(1, cmd.mid(6).toInt(), 5000);
            QVector<QRect> surfaces;
            for (auto& w : manager.m_windows) surfaces.append(w->surfaceScreenRect());
            QJsonArray us;
            OcclusionMonitor::State state;
            for (int i = 0; i < n; ++i) {
                const qint64 a = qpcNs();
                state = OcclusionMonitor::compute(surfaces);
                us.append((qpcNs() - a) / 1000.0);
            }
            int covered = 0, clipRects = 0;
            for (bool c : state.covered) covered += c ? 1 : 0;
            for (const auto& c : state.clip) clipRects += c.size();
            emitJson({{"type", "probe"}, {"microseconds", us}, {"covered", covered}, {"clipRects", clipRects}});
        } else if (cmd == "ping") {
            emitJson({{"type", "pong"}});
        } else if (cmd == "quit") {
            sampler.stop();
            manager.removeWallpaper();
            app.quit();
        }
    };

    std::thread reader([&] {
        std::string line;
        while (std::getline(std::cin, line)) {
            const QString cmd = QString::fromStdString(line).trimmed();
            QMetaObject::invokeMethod(&app, [&handle, cmd] { handle(cmd); }, Qt::QueuedConnection);
            if (cmd == "quit") return;
        }
        QMetaObject::invokeMethod(&app, [&handle] { handle("quit"); }, Qt::QueuedConnection);
    });
    reader.detach();

    // Hard upper bound: a lost runner must not leave a wallpaper window behind.
    QTimer::singleShot(45 * 60 * 1000, &app, [&handle] { handle("quit"); });

    if (!manager.setWallpaper(args[1])) {
        emitJson({{"type", "error"}, {"message", "setWallpaper failed"}});
        return 1;
    }
    const int rc = app.exec();
    emitJson({{"type", "exit"}});
    std::fflush(stdout);
    // The detached stdin reader may still be blocked; skip static teardown races
    // only after the manager has removed the wallpaper.
    return rc;
}
