#pragma once

#include <QByteArray>
#include <QSettings>
#include <QString>
#include <QStringList>
#include "Theme.h"
#include "BinaryRainConfig.h"

// Thin wrapper around QSettings (stored in the registry under
// HKCU\Software\Motiva via the default Windows QSettings backend).
// No cloud/account/internet dependency.
class SettingsManager {
public:
    SettingsManager();

    QString videoPath() const;
    void setVideoPath(const QString& path);

    int volume() const;
    void setVolume(int percent);

    bool muted() const;
    void setMuted(bool muted);

    bool loop() const;
    void setLoop(bool loop);

    int scalingMode() const; // maps to ScalingMode enum int
    void setScalingMode(int mode);

    int monitorSelection() const; // maps to MonitorSelection enum int
    void setMonitorSelection(int selection);

    int specificMonitorIndex() const;
    void setSpecificMonitorIndex(int index);

    bool startWithWindows() const;
    void setStartWithWindows(bool enabled);

    // The real user-facing Motiva executable path - resolves the dev-build
    // vs. deployed (resources/bin + deployment-root launcher) layout
    // difference exactly like startWithWindows's own autostart target does
    // (this IS that same resolution, promoted to public so Windows Search
    // shortcut / Explorer integration can reuse it instead of re-deriving
    // it - see WindowsShellIntegration.h).
    static QString motivaExecutablePath();

    // Default false: an opt-in Windows Search / Start Menu shortcut - see
    // WindowsShellIntegration::CreateStartMenuShortcut/RemoveStartMenuShortcut,
    // which the setter below actually invokes.
    bool showInWindowsSearch() const;
    void setShowInWindowsSearch(bool enabled);

    // Default false: the opt-in Explorer "Motiva >" context menu (Set as
    // background / Add to playlist) for supported media - see
    // WindowsShellIntegration::RegisterExplorerMenu/UnregisterExplorerMenu,
    // which the setter below actually invokes. The playlist entries are
    // kept in sync by MainWindow (it owns the library).
    bool explorerIntegrationEnabled() const;
    void setExplorerIntegrationEnabled(bool enabled);
    // Playlist most recently targeted from Explorer ("Add to <name>" shortcut); 0 = none.
    qint64 explorerLastPlaylistId() const;
    void setExplorerLastPlaylistId(qint64 id);

    // Browser extension bridge (BrowserIntegration): registers Motiva's
    // Native Messaging host for Chrome/Edge/Brave. OFF by default. Enabling
    // returns false (reason in *error) if the helper exe is missing.
    bool browserExtensionEnabled() const;
    bool setBrowserExtensionEnabled(bool enabled, QString* error = nullptr);

    // Optional local backup of media (BackupManager). OFF by default: until
    // the user turns it on, Motiva never copies, scans or uploads media.
    bool backupEnabled() const;
    void setBackupEnabled(bool enabled);

    // Living Workspace (M02-T07): gate for every shell read/write of the workspace
    // engine. OFF by default; when off, no shell call is made (key "workspace/enabled").
    bool workspaceEnabled() const;
    void setWorkspaceEnabled(bool enabled);

    // M05-T04: ambient layer gate (key "workspace/ambientEnabled"). OFF by default; when off the
    // coordinator is never created and no scene reaches any wallpaper window.
    bool workspaceAmbientEnabled() const;
    void setWorkspaceAmbientEnabled(bool enabled);
    // Live-check seed only (not a product setting): "x,y,w,h;x,y,w,h" regions added to the ambient
    // scene at startup when the ambient gate is on. Empty by default.
    QString workspaceAmbientTestRegions() const;

    // --- Notifications (see NotificationManager) ---
    // In-app toasts and Windows desktop notifications are independent
    // channels; the five category switches below apply to both. Defaults:
    // everything on - desktop delivery is still limited to errors,
    // warnings, background-task completion and playback failures, and only
    // while Motiva is not the foreground app.
    bool notifyInApp() const;
    void setNotifyInApp(bool enabled);
    bool notifyDesktop() const;
    void setNotifyDesktop(bool enabled);
    bool notifySuccess() const;
    void setNotifySuccess(bool enabled);
    bool notifyError() const;
    void setNotifyError(bool enabled);
    bool notifyWarning() const;
    void setNotifyWarning(bool enabled);
    bool notifyBackground() const;
    void setNotifyBackground(bool enabled);
    bool notifyPlayback() const;
    void setNotifyPlayback(bool enabled);

    // How the Settings window presents its groups: 0 = Tabs (default),
    // 1 = Sidebar, 2 = Grouped page. Presentation only.
    // Playlists window size/position (QWidget::saveGeometry blob); empty = never saved.
    int playlistSidebarWidth() const; // 0 = default
    void setPlaylistSidebarWidth(int width);
    QByteArray playlistWindowGeometry() const;
    void setPlaylistWindowGeometry(const QByteArray& geometry);

    int settingsLayout() const;
    void setSettingsLayout(int layout);

    bool wasWallpaperActive() const;
    void setWasWallpaperActive(bool active);

    // Battery policy per media type (see WallpaperManager's battery
    // suspend/resume logic). Videos default true (migrated from the old
    // shared app/showVideoOnBattery key when present); images default false,
    // matching the former "images are never shown on battery" behavior.
    // Opt-in anonymous performance statistics + automatic optimization profiles.
    // OFF by default; see PerfProbe / ProfileSync.
    bool performanceIntelligenceOptIn() const;
    void setPerformanceIntelligenceOptIn(bool enabled);
    bool playVideosOnBattery() const;
    void setPlayVideosOnBattery(bool enabled);
    bool playImagesOnBattery() const;
    void setPlayImagesOnBattery(bool enabled);

    // Procedural Binary Rain wallpaper: the selected preset (or Custom) and
    // the parameter values, stored under "binaryRain/*". Reads are validated
    // (unknown preset -> Classic, out-of-range values clamped); a named
    // preset always loads with that preset's current table values.
    BinaryRain::Config binaryRainConfig() const;
    void setBinaryRainConfig(const BinaryRain::Config& config);

    // The single selected Motiva Theme (see Theme::AppTheme) - replaces
    // the old two-axis Appearance x Visual Style settings. If neither
    // "app/theme" nor any legacy key has ever been written, defaults to
    // DarkAurora. If "app/theme" is absent but a legacy Appearance/Visual
    // Style value exists (pre-Theme-system installs), one-time migrates
    // via Theme::migrateLegacySettings() - see Theme.h.
    Theme::AppTheme theme() const;
    void setTheme(Theme::AppTheme theme);

    // The single app-wide accent color (applies to every theme; stored once
    // as "theme/accent"). Invalid QColor = none chosen, each theme keeps its
    // own built-in accent. Migrates a legacy per-theme accent on first read.
    QColor accentColor() const;
    void setAccentColor(const QColor& color); // invalid clears
    // Pushes the saved accent into Theme (call before applyTheme).
    void loadThemeOverrides() const;

    // --- Legacy (Motiva 1.1) single image playlist ---
    // Read once by PlaylistLibrary to migrate into the .mtv library, then
    // cleared - playlists now live only in the library (one source of truth).
    QStringList playlistPaths() const;
    int playlistCurrentIndex() const;
    bool playlistEnabled() const;
    bool playlistRotateOnUnlock() const;
    bool playlistRotateOnWindowsStart() const;
    bool playlistRotateOnInterval() const;
    int playlistIntervalMinutes() const;
    void clearLegacyPlaylistSettings();

    // Identity (logon time) of the Windows session Motiva last ran in -
    // see PlaylistRotation::currentWindowsSessionStamp(). 0 = never seen.
    qint64 lastWindowsSessionStamp() const;
    void setLastWindowsSessionStamp(qint64 stamp);

    // --- Cleanup & Reset (see CleanupManager) ---
    // All of these go through this one QSettings instance - Motiva's only
    // settings store (HKCU\Software\Motiva\Motiva) - never raw registry
    // deletes, and never anything outside Motiva's own keys besides the
    // integration entries the setters below already own.

    // True if any Windows integration this app installs is switched on
    // (Start with Windows, Start Menu shortcut, Explorer verbs).
    bool hasWindowsIntegration() const;
    // Switches all three off through their own setters, so the Run value,
    // Start Menu shortcut and Explorer verbs are actually removed.
    void disableWindowsIntegration();
    // "Delete Data": removes saved media references (the current media
    // path, the wallpaper-was-active flag, legacy v1.1 playlist keys).
    // Preferences (theme, volume, scaling...) are untouched.
    void clearDataReferences();
    // "Reset preferences": Windows integration off, then every user
    // preference back to its default. Saved media references and app
    // state (session stamp) are untouched.
    void resetPreferences();
    // "Factory Reset": Windows integration off, then every Motiva setting
    // removed - the next read of any key returns its built-in default,
    // exactly like a fresh install.
    void resetAll();

private:
    QSettings m_settings;
};
