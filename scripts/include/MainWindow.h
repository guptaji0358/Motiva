#pragma once

#include <functional>
#include <vector>

#include <QMainWindow>
#include <QPointer>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <QStackedLayout>
#include <QStringList>
#include <memory>
#include "BrowserApplyTracker.h"
#include "WallpaperManager.h"
#include "SettingsManager.h"
#include "RecoveryState.h"
#include "InstanceIpc.h"

class QVideoWidget;
class GlCanvas;
class GlMenu;
class GlButton;
class GlLabel;
class GlPanel;
class GlPreview;
class SettingsDialog;
class BinaryRainWindow;
class PlaylistLibrary;
class PlaylistRotation;
class PlaylistDialog;
class CleanupManager;
class BackupManager;
class WebMediaCache;
class ThemeTransitionOverlay;
class VirtualDesktopSession;
class QDragEnterEvent;
class QDragMoveEvent;
class QDragLeaveEvent;
class QDropEvent;
class QMimeData;
class QTimer;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    // Result of an add-to-playlist request: ok only when something was really
    // added; message is the reason otherwise (also what the browser is told).
    struct PlaylistAddOutcome {
        bool ok = false;
        QString message;
    };
    // initialExplorerFile: a file path handed off from Explorer's "Set as
    // background" verb via the command line (see main.cpp) when THIS
    // process is the one that wins the single-instance lock. Loaded and
    // applied at the end of construction via the same
    // handleExplorerRequestedFile() helper the InstanceIpc::fileReceived
    // path uses - see MainWindow.cpp.
    // initialPlaylistId/initialPlaylistFile: same, for Explorer's
    // "Motiva > Add to playlist" submenu - the file is added to the playlist
    // with that exact id (0 = "Create New Playlist...") instead of becoming
    // current media. Empty file = no request.
    explicit MainWindow(bool startMinimized, const QString& initialExplorerFile = QString(),
        qint64 initialPlaylistId = 0, const QString& initialPlaylistFile = QString(), QWidget* parent = nullptr);
    ~MainWindow() override;

    // Opens the simulated Virtual Desktop Preview full screen on this
    // window's monitor. Empty `independentSource` previews the media currently
    // in Motiva's shared player (what the desktop wallpaper shows) without
    // controlling it; a non-empty source (path / URL / Binary Rain) is played
    // in its own muted player, so the real wallpaper is never affected.
    // No-op while a preview is already open.
    void enterVirtualDesktop(const QString& independentSource = QString());

    // Call once the window has been shown (or deliberately kept hidden for a
    // tray start). Runs the heavy half of startup - previous-media restore,
    // playlist/Windows-session startup, Explorer hand-offs, wallpaper
    // re-apply - after the complete UI is already visible, instead of before
    // the window ever appears. Never blocks on Explorer/D3D/attach.
    void beginDeferredStartup();

    // Every extension Explorer's "Set as background" verb should be
    // registered for - the same backend-decodable video containers Open
    // Media/drag & drop already accept, plus GIF and the decodable still-
    // image formats (see
    // isSupportedLocalMediaFile in MainWindow.cpp). Public/static so
    // SettingsManager::setExplorerIntegrationEnabled() can reuse this
    // exact validation logic instead of re-deriving/hardcoding a format
    // list - see WindowsShellIntegration::RegisterSetBackgroundVerb.
    static QStringList explorerIntegrationExtensions();

protected:
    void closeEvent(QCloseEvent* event) override;
    // Re-picks every theme-aware icon (Settings/Set-Wallpaper/Remove-
    // Wallpaper) whenever the active Motiva Theme changes (QApplication::
    // setPalette() inside Theme::applyTheme() triggers this event on every
    // top-level widget) - otherwise an icon chosen for the OLD theme would
    // stay on screen (e.g. invisible dark-on-dark) until something else
    // happened to call updatePrimaryButtonUi()/refresh the Settings icon.
    // See Theme::iconVariant() and the icon-path functions in MainWindow.cpp.
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    // Borderless window: Windows still handles dragging, edge/corner
    // resizing, snapping and double-click maximize through hit-testing
    // (WM_NCHITTEST) against the GL canvas' title strip.
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    void showEvent(QShowEvent* event) override;
    // Drag & drop entry points - accepts a local video file or a web
    // video URL dropped anywhere on the window, with the video preview
    // area as the visual target (see dragEnterEvent's hint text). Feeds
    // into the same loadVideoSource() the Open Video button uses - no
    // second video-loading path.
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    // The UI must distinguish "a video is loaded/previewable" from
    // "the desktop wallpaper is actually active" - see CLAUDE.md's
    // "VideoWallpaper UI Redesign" notes. These states drive the single
    // primary button's label/enabled-state and the status indicator; they
    // are a UI-layer concept only, never fed back into WallpaperManager.
    enum class WallpaperUiState {
        NoVideo,   // nothing loaded yet
        Ready,     // video loaded/previewable, desktop wallpaper untouched
        Applying,  // user clicked Set as Wallpaper; attach requested but not yet verified
        Active,    // attach verified (frames confirmed reaching the desktop)
        Error      // last attach/apply attempt failed
    };

private slots:
    void onChooseVideo();
    // Third input method's two entry points - both validate then hand
    // off to the same loadVideoSource() the Open Video button and drag &
    // drop already use (see MainWindow.cpp's DropZoneWidget comment).
    void onPasteVideoLink();
    void onPasteShortcut();
    void onSetWallpaper();
    void onRemoveWallpaper();
    // Unloads the video currently loaded in Motiva's own player/preview
    // (the last source loaded via Open Video / Drag & Drop / Paste URL) -
    // a distinct action from onRemoveWallpaper() above, which only detaches
    // Motiva from the desktop wallpaper. Does not delete the file and does
    // not touch m_settings' persisted video path (the closest thing this
    // app has to "history"/recent-item storage) - see MainWindow.cpp.
    void onRemoveVideo();
    void onPrimaryButtonClicked();
    void onPlayPause();
    void onWallpaperError(const QString& message);
    void onWallpaperVerified();
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void onPreviewFrameReady();
    void onExitRequested();
    void onVirtualDesktopFinished();
    void recoverOrActivate();
    void openSettings();
    void openBinaryRain();
    // Connected to InstanceIpc::fileReceived - a running instance's
    // handling of a file handed off from Explorer's "Set as background"
    // verb while it's already running (see main.cpp/InstanceIpc.h).
    void onExplorerFileReceived(const QString& path);
    // Explorer "Motiva > Add to playlist" (command line or InstanceIpc):
    // adds `path` to the playlist with exactly this id, or - for 0 - asks
    // for a name and creates a new playlist of the file's type first.
    PlaylistAddOutcome onAddToPlaylistReceived(qint64 playlistId, const QString& pathList); // paths joined by '\n'
    // A request relayed from the browser extension (InstanceIpc /
    // MotivaBrowserHost.exe): playlist list, upload chunks, or a media action
    // (wallpaper / add to playlist / cache) on a web picture or video. Web
    // files are first stored by WebMediaCache; everything then uses the cached
    // local file. Replies go back to `hostWindow` as JSON with the request id.
    void onBrowserRequest(quintptr hostWindow, const QString& json);
    void openPlaylist();
    // "Set as Wallpaper" from PlaylistDialog: makes `playlistId` the active
    // playlist, makes its current item the current media, and runs the
    // normal Set as Wallpaper path if the wallpaper isn't already active.
    void onApplyPlaylistToDesktop(qint64 playlistId, qint64 categoryId);
    // A video finished (VideoPlayer::endOfMedia). Advances an active video
    // playlist; does nothing for standalone media.
    void onPlayerEndOfMedia();
    // Cleanup & Reset hooks (see CleanupManager): release the wallpaper and
    // current media before data is removed; restart after a Factory Reset.
    void releaseMediaForCleanup();
    void restartAfterFactoryReset();
    // Rewrites the Explorer "Add to playlist" entries from the library
    // (only while Explorer integration is on). Unless forced, skipped when
    // nothing shown in the menu (id, name, type, order) changed.
    void syncExplorerPlaylistMenu(bool force = false);

private:
    void buildUi();
    void layoutGl(const QSizeF& size);
    void updateWindowButtons();
    void buildTray();
    void restoreSettingsToUi();
    void updatePlayPauseLabel();
    // Enables Play/Pause (button + tray) only for media that actually
    // plays - disabled for a still image. Called whenever the current
    // media changes.
    void updatePlayPauseAvailability();
    // Scales the player's current frame into the preview label at its
    // current size. Called per decoded frame and on the label's own
    // Show/Resize (see eventFilter) - a still image has only one frame,
    // so it can't rely on a later frame to correct the preview size.
    void renderPreviewFrame();
    void applyVideoInfoUi();
    void setUiState(WallpaperUiState state);
    void updateStatusUi();
    void updatePrimaryButtonUi();
    // Enabled/disabled state of the standalone "Remove Current Video"
    // button - driven purely by m_hasCurrentVideo, same gating rule as
    // the old Remove Wallpaper button used (Open/Drop/Paste enable it,
    // a startup-restored path never does).
    void updateRemoveVideoButtonUi();

    // Shared by the Open Video button and drag & drop: source is either a
    // local filesystem path or an http(s) video URL - see
    // isUsableVideoSource. Centralizes the "load + persist + update UI"
    // sequence so drag & drop is strictly an additional input method into
    // the existing pipeline, not a parallel one.
    // fromPlaylist: the image playlist is supplying this source. Any other
    // caller is an explicit single-media pick (Open Media, drop, paste,
    // Explorer "Set as background"), which switches the playlist off so
    // automatic rotation can't replace what the user just chose.
    void loadVideoSource(const QString& source, bool fromPlaylist = false);
    // Makes the active playlist's current item the current media (and so
    // the wallpaper, if one is active) - the only place a playlist reaches
    // the wallpaper pipeline. Skips missing files via PlaylistModel::advance.
    void applyPlaylistItem();
    // A playlist is active AND its current item is what's loaded.
    bool isPlaylistDrivingMedia() const;
    // Video playlists play each video once (so endOfMedia fires); anything
    // else uses the normal Loop video behavior. See VideoPlayer::setSequencedPlayback.
    void updatePlayerSequencing();
    void syncPlaylistDialogState();
    // True if source is either an existing local file or a syntactically
    // valid http(s) URL - the same check used to decide whether a
    // drag-and-dropped or persisted/recovered source is still usable.
    // Deliberately does NOT accept arbitrary text that merely looks like
    // a path - see MainWindow.cpp's dropEvent comment.
    static bool isUsableVideoSource(const QString& source);
    // Inspects dropped MIME data for a single best local-file or web-URL
    // video candidate (first supported one wins - see MainWindow.cpp).
    // If more than one candidate was present, extraCandidateCount is set
    // so the caller can inform the user without guessing which one they
    // "meant".
    static QString extractDroppedVideoSource(const QMimeData* mimeData, int* extraCandidateCount);
    void setDragHintActive(bool active);
    void setDragInvalidActive(bool active);
    // Single source of truth for which preview-stack page is shown and
    // what state the animated drop zone is in - derived from
    // m_dragHintActive/m_dragInvalidActive/m_selectedVideoPath rather than
    // scattering that logic across every call site that changes one of
    // them.
    void refreshDropZoneVisual();
    // Briefly shows the drop zone's Invalid visual (same one drag & drop
    // uses for an unsupported drag) then returns to Idle - used to give
    // pasted-but-unrecognized clipboard content the same subtle "that's
    // not a video" feedback, without a blocking dialog.
    void flashDropZoneInvalid();
    // Shared by the constructor's initialExplorerFile handling and
    // onExplorerFileReceived() above - one implementation of "apply a
    // file Explorer's Set as background verb supplied," not two. Valid
    // media loads via the existing loadVideoSource()/onSetWallpaper()
    // convergence point; anything else reuses the existing
    // onWallpaperError() warning/tray-message path rather than a new one.
    void handleExplorerRequestedFile(const QString& path);
    void completeStartup();
    // Runs `fn` now, or - if deferred startup hasn't finished - right after
    // it does (IPC hand-offs from a second launch must not race the restore).
    void runAfterStartup(std::function<void()> fn);
    PlaylistAddOutcome createPlaylistFromExplorer(const QStringList& files, bool video,
                                                  const QString& suggestedName = QString(), bool mixed = false);
    // Browser "wallpaper" request awaiting the REAL result. The reply is sent
    // only by finishBrowserApply(): wallpaperVerified (frames presenting),
    // wallpaperSuspendedForBattery (applied but hidden), a definitive
    // errorOccurred, a newer request replacing it, or the timeout.
    // `path` is the file this request applies: a verification/battery signal
    // confirms it only while that same file is the active wallpaper source, so a
    // stale signal (older request, manual change) cannot confirm a newer one.
    void beginBrowserApply(const QString& path, std::function<void(bool, const QString&)> reply);
    // Rules (exactly-once reply, "only while that file is active") live in BrowserApplyTracker (unit-tested).
    void finishBrowserApply(bool ok, const QString& detail);           // unconditional (timeout, rejection)
    void confirmBrowserApplyIfActive(const QString& detail);           // verified / battery-hidden
    void failBrowserApplyIfActive(const QString& detail);              // playback error of the request's own file
    void rejectRequestedFile(const QString& path);                     // unsupported/missing file requested
    void supersedeBrowserApplyUnlessActive(const QString& newPath);    // a different source was loaded
    void cancelBrowserApply(const QString& detail);                    // wallpaper removed / selection cleared
    BrowserApplyTracker m_browserApply;
    QTimer* m_browserApplyTimer = nullptr;
    void showExplorerPlaylistError(const QString& message);

    std::unique_ptr<WallpaperManager> m_manager;
    SettingsManager m_settings;
    RecoveryState m_recoveryState;
    InstanceIpc m_ipc;
    WebMediaCache* m_webCache = nullptr;
    bool m_startMinimized = false;
    QString m_initialExplorerFile;
    qint64 m_initialPlaylistId = 0;
    QString m_initialPlaylistFile;
    bool m_startupComplete = false;
    std::vector<std::function<void()>> m_postStartupTasks;
    PlaylistLibrary* m_library = nullptr;
    PlaylistRotation* m_rotation = nullptr;
    PlaylistDialog* m_playlistDialog = nullptr;
    SettingsDialog* m_settingsDialog = nullptr;
    BinaryRainWindow* m_binaryRainWindow = nullptr;
    CleanupManager* m_cleanup = nullptr;
    BackupManager* m_backup = nullptr;
    // Coalesces bursts of PlaylistLibrary::playlistsChanged into one
    // Explorer-menu sync; m_explorerMenuSignature is what was last written.
    QTimer* m_explorerMenuSyncTimer = nullptr;
    QString m_explorerMenuSignature;
    // Mirrors SettingsDialog's own overlay whenever a theme transition it
    // starts also restyles MainWindow (see its themeTransitionStarted/
    // Finished signals) - both top-level windows repaint from the same
    // palette/stylesheet swap, so both need covering.
    ThemeTransitionOverlay* m_themeTransitionOverlay = nullptr;

    QString m_selectedVideoPath;
    WallpaperUiState m_uiState = WallpaperUiState::NoVideo;
    QString m_lastErrorMessage;

    // True only while the user has explicitly loaded a video THIS
    // session via Open Video, drag & drop, or Paste Video URL - i.e.
    // whenever MainWindow::loadVideoSource() (the one convergence point
    // all three of those use) has run and Remove hasn't undone it yet.
    // Deliberately distinct from m_selectedVideoPath, which also holds
    // whatever video was merely restored from settings/history at
    // startup for the in-app preview - that "recent" restore must NOT by
    // itself make Remove Wallpaper clickable. False at construction and
    // reset to false after a successful Remove; see loadVideoSource()/
    // onRemoveWallpaper()/updatePrimaryButtonUi().
    bool m_hasCurrentVideo = false;

    // True while WallpaperManager has temporarily hidden the video
    // because the system is on battery and "Show video on battery" is
    // off - purely a status-text concern here (see updateStatusUi); the
    // actual show/hide decision and lifecycle live entirely in
    // WallpaperManager.
    bool m_batterySuspended = false;
    bool m_dragHintActive = false;
    bool m_dragInvalidActive = false;
    GlCanvas* m_canvas = nullptr;
    GlPanel* m_titlePanel = nullptr;
    GlPanel* m_dockPanel = nullptr;
    GlLabel* m_logo = nullptr;
    GlLabel* m_titleLabel = nullptr;
    GlLabel* m_taglineLabel = nullptr;
    GlPreview* m_preview = nullptr;
    GlLabel* m_fileNameLabel = nullptr;
    GlLabel* m_fileDetailsLabel = nullptr;
    QString m_lastVideoDetailsText;
    GlLabel* m_statusDot = nullptr;
    GlLabel* m_statusLabel = nullptr;
    GlButton* m_minButton = nullptr;
    GlButton* m_maxButton = nullptr;
    GlButton* m_closeButton = nullptr;
    GlButton* m_settingsButton = nullptr;
    GlButton* m_playlistButton = nullptr;
    GlButton* m_binaryRainButton = nullptr;
    GlButton* m_openVideoButton = nullptr;
    GlButton* m_removeVideoButton = nullptr;
    GlButton* m_pasteLinkButton = nullptr;
    GlButton* m_virtualDesktopButton = nullptr;
    QPointer<VirtualDesktopSession> m_virtualDesktop;
    bool m_restoreAfterVirtualDesktop = false; // main window was visible when the preview opened
    GlButton* m_playPauseButton = nullptr;
    GlButton* m_primaryButton = nullptr;

    QSystemTrayIcon* m_tray = nullptr;
    GlMenu* m_trayMenu = nullptr;
    QAction* m_trayPlayAction = nullptr;
    QAction* m_trayPauseAction = nullptr;
    QAction* m_trayMuteAction = nullptr;
};
