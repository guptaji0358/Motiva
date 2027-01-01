#include <QApplication>
#include <QSystemTrayIcon>
#include <QMessageBox>
#include <QIcon>
#include <QFile>
#include <QTextStream>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QSharedMemory>
#include <QStringList>
#include <QDebug>
#include <exception>
#include <cstdio>
#include <windows.h>
#include "MainWindow.h"
#include "StartupDiagnostics.h"
#include "InstanceIpc.h"
#include "Theme.h"
#include "MotivaToolTip.h"
#include "SettingsManager.h"
#ifdef MOTIVA_ENABLE_RUST
#include "NativeBridge.h"
#endif
#ifdef MOTIVA_ENABLE_WORKSPACE
#include "workspace/ShellWorker.h"
#include <QAbstractNativeEventFilter>
#include <memory>
#endif

namespace {

#ifdef MOTIVA_ENABLE_WORKSPACE
// Tells the shell worker that Explorer restarted. The broadcast reaches every top-level
// window, so repeats within one restart are expected and harmless.
class ExplorerRestartFilter final : public QAbstractNativeEventFilter {
public:
    explicit ExplorerRestartFilter(motiva::workspace::ShellWorker& worker)
        : m_worker(worker), m_taskbarCreated(RegisterWindowMessageW(L"TaskbarCreated")) {}

    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr*) override {
        if (eventType == "windows_generic_MSG" && m_taskbarCreated != 0
            && static_cast<MSG*>(message)->message == m_taskbarCreated) {
            m_worker.notifyExplorerRestarted();
        }
        return false;  // WallpaperManager handles the same message
    }

private:
    motiva::workspace::ShellWorker& m_worker;
    const UINT m_taskbarCreated;
};
#endif

void fileLogHandler(QtMsgType type, const QMessageLogContext&, const QString& msg) {
    static QFile logFile([] {
        QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        QDir().mkpath(dir);
        return dir + "/Motiva.log";
    }());
    static bool opened = [] {
        // A second launch attempt (see main()'s single-instance handling)
        // opens this same file for append at nearly the same instant the
        // running instance may itself be mid-write; a transient sharing
        // violation there was observed in testing to silently drop that
        // process's entire log output (including the "Second instance
        // detected"/IPC lines this file's whole purpose depends on for
        // diagnosing this exact scenario). A few short retries is enough -
        // this is a brief race, not a persistent lock.
        for (int attempt = 0; attempt < 5; ++attempt) {
            if (logFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                return true;
            }
            Sleep(20);
        }
        return false;
    }();
    if (!opened) {
        return;
    }
    const char* level = "INFO";
    if (type == QtWarningMsg) level = "WARN";
    else if (type == QtCriticalMsg) level = "ERROR";
    else if (type == QtFatalMsg) level = "FATAL";

    // Qt's Append mode only seeks to end-of-file once, at open() time - it
    // does not reseek before every write. With a second process (see
    // main()'s IPC hand-off on a second launch attempt) opening this same
    // file later and writing through its own handle, both processes' idea
    // of "end of file" can go stale as the other one keeps appending,
    // corrupting/interleaving lines (confirmed by testing: a second
    // process's line landed mid-way through an existing one). Seeking to
    // the true current end immediately before every write avoids this.
    logFile.seek(logFile.size());
    QTextStream stream(&logFile);
    stream << QDateTime::currentDateTime().toString("yyyy-MM-ddTHH:mm:ss.zzz") << " [" << level << "] " << msg << '\n';
    stream.flush();
}

} // namespace

int main(int argc, char* argv[]) {
    // Very first line: reference point for every StartupDiagnostics mark
    // recorded anywhere else in the process, including ones that could fire
    // before the log handler below is installed.
    StartupDiagnostics::instance().start();
    StartupDiagnostics::instance().mark("mainStart");
    qInstallMessageHandler(fileLogHandler);
    // One GL share group for every QOpenGLWidget (main window, dialogs, and the
    // virtual-desktop preview's per-monitor windows) so GPU resources such as
    // textures and glyph caches are not duplicated per window. Must be set
    // before the QApplication exists.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication app(argc, argv);
    app.setApplicationName("Motiva");
    app.setOrganizationName("Motiva");
    app.setQuitOnLastWindowClosed(false);
    // Process-wide default so dialogs without an explicit icon (e.g. the
    // "no system tray" QMessageBox below) still show Motiva's own icon
    // rather than a generic one. MainWindow/its tray icon set the same
    // resource explicitly too - see MainWindow.cpp's kAppIconResourcePath.
    app.setWindowIcon(QIcon(":/application/motiva.ico"));
    // The selected Motiva Theme (see Theme.h) is the one, fully
    // deterministic source of truth for the app's appearance - applied
    // once here (both QPalette and the global stylesheet, together) so
    // there's no separate "half-styled" moment before MainWindow exists.
    // SettingsDialog re-applies live via Theme::applyTheme() when the
    // user picks a different theme mid-session, so this is only the
    // startup value. No transition overlay here - that's a live-change-
    // only affordance (see SettingsDialog).
    {
        SettingsManager startupSettings;
        const Theme::AppTheme theme = startupSettings.theme();
        startupSettings.setTheme(theme); // persists the one-time legacy migration, if any
        startupSettings.loadThemeOverrides();
        Theme::applyTheme(theme);
    }
    // One Motiva-styled tooltip for every existing toolTip (see MotivaToolTip.h).
    MotivaToolTip::install(&app);

    // Parsed once, before the single-instance branch below, since which
    // instance ends up handling it (this one, directly, vs. an existing
    // one via IPC) depends on the very next check.
    bool startMinimized = false;
    bool afterReset = false;
    QString explorerSelectedFile;
    QString explorerPlaylistFile;
    qint64 explorerPlaylistId = 0; // 0 = "Create New Playlist..."
    // QCoreApplication::arguments() (rather than a raw argv scan) handles
    // Windows' own command-line quoting correctly - Explorer's "Set as
    // background" verb supplies the selected path quoted, since it may
    // contain spaces (see WindowsShellIntegration::RegisterSetBackgroundVerb's
    // registered command).
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i) {
        if (args[i] == QLatin1String("--autostart")) {
            startMinimized = true;
        } else if (args[i] == QLatin1String("--after-reset")) {
            afterReset = true;
        } else if (args[i] == QLatin1String("--set-background") && i + 1 < args.size()) {
            explorerSelectedFile = args[++i];
        } else if (args[i] == QLatin1String("--add-to-playlist-id") && i + 2 < args.size()) {
            // Explorer "Motiva > Add to playlist > <playlist>": the exact
            // playlists.id - never a name lookup. Anything malformed is ignored.
            bool ok = false;
            const qint64 id = args[i + 1].toLongLong(&ok);
            if (ok && id > 0) {
                explorerPlaylistId = id;
                explorerPlaylistFile = args[i + 2];
            }
            i += 2;
        } else if (args[i] == QLatin1String("--explorer-add") && i + 2 < args.size()) {
            // Explorer menu (MotivaShell.dll): "<playlistId|0 = new> <file>", the
            // file lists every selected path, one per line (UTF-8). It is a
            // one-shot hand-off, so it is deleted once read. Paths are joined
            // with '\n' (never valid in a path), as InstanceIpc carries them.
            bool ok = false;
            const qint64 id = args[i + 1].toLongLong(&ok);
            QFile list(args[i + 2]);
            if (ok && id >= 0 && list.open(QIODevice::ReadOnly)) {
                QStringList paths;
                for (const QByteArray& line : list.readAll().split('\n')) {
                    const QString path = QString::fromUtf8(line).trimmed();
                    if (!path.isEmpty()) {
                        paths << path;
                    }
                }
                list.close();
                if (!paths.isEmpty()) {
                    explorerPlaylistId = id;
                    explorerPlaylistFile = paths.join(QLatin1Char('\n'));
                }
            }
            QFile::remove(args[i + 2]);
            i += 2;
        } else if (args[i] == QLatin1String("--add-to-new-playlist") && i + 1 < args.size()) {
            explorerPlaylistId = 0;
            explorerPlaylistFile = args[++i];
        }
    }

    // Two instances would each attach their own competing render window to
    // the desktop (fighting over z-order every health-check tick), so only
    // ever allow one to run at a time.
    QSharedMemory singleInstanceLock("Motiva-SingleInstanceLock");
    bool ownsLock = singleInstanceLock.create(1);
    // Relaunched by Factory Reset (MainWindow::restartAfterFactoryReset):
    // the previous process is still shutting down and holds the lock for a
    // moment - wait for it (bounded) instead of handing off to it via IPC.
    for (int attempt = 0; afterReset && !ownsLock && attempt < 100; ++attempt) {
        Sleep(100);
        ownsLock = singleInstanceLock.create(1);
    }
    if (!ownsLock) {
        // Another instance is already running. Instead of silently exiting
        // (which previously left the user no way to recover a stuck
        // instance short of End Task), ask it to recover/activate itself
        // via IPC, then exit - single-instance semantics are unchanged,
        // exactly one process ever runs. A file supplied via Explorer's
        // "Set as background" verb is forwarded to that existing instance
        // instead of a bare recovery request - no second Motiva process is
        // ever created for this.
        if (!explorerSelectedFile.isEmpty()) {
            InstanceIpc::sendSetBackgroundRequest(explorerSelectedFile);
        } else if (!explorerPlaylistFile.isEmpty()) {
            InstanceIpc::sendAddToPlaylistRequest(explorerPlaylistId, explorerPlaylistFile);
        } else {
            InstanceIpc::sendRecoverRequest();
        }
        return 0;
    }

    // During Windows startup Explorer's tray often does not exist yet, so
    // this is routinely false for a few seconds after sign-in. It used to be
    // a modal QMessageBox, which blocked Motiva before any window existed
    // (and a second launch could not reach it). QSystemTrayIcon re-adds
    // itself when Explorer announces TaskbarCreated, so just note it.
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qWarning() << "[Lifecycle] System tray not available yet - continuing; the tray icon "
                      "appears once Explorer creates it.";
    }

#ifdef MOTIVA_ENABLE_RUST
    // Optional: nothing depends on it yet, so a failure is only logged.
    NativeBridge native;
    if (native.load()) {
        qInfo() << "[Native] motiva_native" << native.version() << "loaded, ABI" << MN_ABI_VERSION;
    } else {
        qWarning() << "[Native] not loaded:" << native.errorString();
    }
#endif

#ifdef MOTIVA_ENABLE_WORKSPACE
    // Living Workspace (M02) shell worker: created only when the user has opted in
    // via "workspace/enabled" (default off). It puts back positions written through it
    // after an Explorer restart (TASK-032); nothing writes any yet.
    std::unique_ptr<motiva::workspace::ShellWorker> shellWorker;
    std::unique_ptr<ExplorerRestartFilter> restartFilter;
    {
        SettingsManager workspaceSettings;
        if (workspaceSettings.workspaceEnabled()) {
            auto worker = std::make_unique<motiva::workspace::ShellWorker>(
                QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                + QStringLiteral("/workspace/written-positions"));
            if (worker->startAndWait()) {
                qInfo() << "[Workspace] ShellWorker started";
                shellWorker = std::move(worker);
                restartFilter = std::make_unique<ExplorerRestartFilter>(*shellWorker);
                app.installNativeEventFilter(restartFilter.get());
            } else {
                qWarning() << "[Workspace] ShellWorker could not initialise COM; workspace disabled for this run";
            }
        }
    }
#endif

    int exitCode = 0;
    try {
        MainWindow window(startMinimized, explorerSelectedFile, explorerPlaylistId, explorerPlaylistFile);
        if (!startMinimized) {
            window.show();
        }
        // Everything heavy (media restore, playlist startup, wallpaper
        // re-apply) runs after the complete window is on screen.
        window.beginDeferredStartup();
        exitCode = app.exec();
    } catch (const std::exception& e) {
        qCritical() << "[Lifecycle] Fatal exception during startup:" << e.what();
        QMessageBox::critical(nullptr, "Motiva", QStringLiteral("Motiva could not start:\n%1").arg(QString::fromUtf8(e.what())));
        exitCode = 1;
    }

#ifdef MOTIVA_ENABLE_WORKSPACE
    // Stop and join the STA thread after the event loop has ended.
    if (shellWorker) {
        app.removeNativeEventFilter(restartFilter.get());
        shellWorker->stopAndJoin();
        shellWorker.reset();
    }
#endif
    return exitCode;
}
