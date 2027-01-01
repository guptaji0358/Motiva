# Modules — responsibilities

Class names are as found in `scripts/include/*.h` (Qt-prefixed `Q*` omitted).
Read the header first; this file only says what each piece owns.

## Entry, lifecycle, IPC

- **main.cpp** — logging (`%TEMP%\Motiva.log`, seek-to-end before each write),
  single-instance `QSharedMemory`, CLI flags: `--autostart`, `--after-reset`,
  `--set-background`, `--add-to-playlist-id <id|0> <file>`, `--add-to-new-playlist`,
  `--explorer-add <playlistId|0> <file>` (paths read from a temp file, joined by `\n`).
- **MainWindow** — borderless GL main window: header, preview, video info,
  primary Set/Remove button, status line, tray menu. Owns `WallpaperUiState`
  (NoVideo / Ready / Applying / Active / Error). Handles drag & drop of MP4/URL
  and browser requests (`onBrowserRequest`). Does **not** auto-reattach on cold
  start (deliberate, see [[decisions]]).
- **InstanceIpc** — message-only window, `WM_COPYDATA`; commands 4 (explorer
  add), 5 (browser request), 6 (reply to browser host); queues requests until
  startup completes.
- **StartupDiagnostics** (header-only singleton) — named checkpoints with ms
  stamps; logged each launch; persisted via `RecoveryState`.
- **RecoveryState** — JSON at AppData, atomic temp-file + `MoveFileExW`; holds
  `cleanExit`, `wallpaperWasAttached`, startup timings. Never authoritative for
  live attach state.

## Wallpaper / desktop

- **WallpaperManager** — one `WallpaperWindow` per monitor; attach on a worker
  (`QtConcurrent`), 300 ms bounded retry while desktop hierarchy is not ready,
  700 ms post-attach verification via `presentedFrameCount`; generation counter
  `m_attachGeneration` discards stale jobs; `wallpaperVerified` / `wallpaperActivated`
  signals; detects external wallpaper change (`WM_SETTINGCHANGE`) and steps aside.
- **WindowsDesktopWallpaper** — the only raw Win32 desktop code: Progman/WorkerW
  lookup, `0x052C` spawn message (throttled to once per generation), SetParent,
  z-order behind `SHELLDLL_DefView`, `RefreshDesktopBackground` (re-apply the
  same wallpaper path as a repaint nudge), `DumpFullHierarchy` diagnostics.
- **WallpaperWindow** — plain Win32 window (own WndProc), owns a
  `D3DWallpaperRenderer`; emits `readyForReattach` (no reattach from here).
- **D3DWallpaperRenderer** — DComp target + D3D11 swap chain; `presentedFrameCount`
  atomic; `recommitAfterReparent()`; `hasValidDCompState/hasValidDevice`.
- **VideoPlayer** — QMediaPlayer/QVideoSink, shared decode, `durationMs()`,
  `loadFile()` accepts local paths or http(s) URLs; `isUsableVideoSource()` checks.
- **SettingsManager** — QSettings wrapper (`app/*`, `backup/*`, `cloud/*`,
  `notifications/*`, `theme/accent` (legacy `themeEditor/<Theme>/colors` migrated+removed), `explorerLastPlaylistId`,
  `settingsLayout`, `wasWallpaperActive`).
- **SettingsDialog** — pages: General, Appearance, Display and Playback,
  Notifications, Integration; layout styles 0 Tabs / 1 Sidebar / 2 Grouped.

- **Binary Rain** (procedural wallpaper, no file) — `BinaryRainConfig` (presets
  table, ranges, validation, "edit => Custom", QSettings `binaryRain/*`
  load/save), `BinaryRainEngine` (CPU raster of falling 0/1 streams, seedable,
  no per-frame allocation) + `BinaryRainFramePool`. `VideoPlayer` runs it as
  `MediaKind::Procedural` (source string `motiva-procedural:binary-rain`, 33 ms
  timer, frames via the normal `frameReady`); `WallpaperManager` passes the first
  target monitor size and suspends it with the battery policy; UI = `BinaryRainWindow` (`scripts/{include,src}/BinaryRainWindow.*`; standalone top-level frameless QWidget, not a QDialog or Settings page, hosting the app's own GL toolkit `GlCanvas` so it looks like Settings/main window: left = `GlPreview` fed by `BinaryRainPreview` (own `BinaryRainEngine`, 960x540, 33 ms, stops when hidden or "Animate preview" off); right = scrolling rows: preset Tab buttons (exclusive; Custom is display-only) + `GlSlider`s Appearance (size, brightness, glow, background) and Animation (speed, density); footer Reset / Close / Use as Wallpaper; Esc/X close). Opened by the header "Binary Rain" button (`:/nav/binary-rain.svg`, shown when the title strip is >680 px) and the tray entry; "Use as Wallpaper" -> `MainWindow::loadVideoSource`. One `BinaryRain::Config` in the window feeds the live player, the preview and `SettingsManager`; re-syncs after Cleanup & Reset. Not offered because the engine has no support: colours, character sets, display selection (2026-12-06; compiled, not run-tested).
  Play/Pause is the existing button. Compiled+unit-tested only for config/engine
  (see [[known-issues]]).

- **Virtual Desktop Preview** (Phase 1, simulated; never touches the real desktop) —
  `VirtualDesktopSession` (lifecycle owner: one source + one window; idempotent `end()`,
  also on `aboutToQuit`), `VirtualDesktopWindow` (frameless top-most full-screen `QWidget` with one
  `GlCanvas`; Esc / "Exit Preview" button close it; pauses an independent source while hidden),
  `VdWallpaperSurface` (GlItem; draws the shared frame straight to GL, placement via `DesktopScaling`),
  `DesktopScaling.h` (header-only Fill/Fit/Stretch/Original geometry; `destRect` + `uvTransform`, now also
  used by `D3DWallpaperRenderer::computeUvTransform`), `PreviewSource`:
  `ActiveWallpaperPreviewSource` (consumer-only listener on the shared player; never loads/plays/pauses it)
  and `IndependentPreviewSource` (own muted `VideoPlayer`, for non-active items / Binary Rain).
  Entry: `MainWindow::enterVirtualDesktop(source = "")` via the "Virtual Desktop" button over the
  preview well (hides MainWindow after `VirtualDesktopSession::firstFramePresented`, restores it on finish). Phase 2: playlist item context menu
  "Preview on Virtual Desktop" -> `PlaylistDialog::virtualDesktopPreviewRequested(path)` ->
  `enterVirtualDesktop(path)` (independent source; available items only). Phase 3 (battery now lives in the
  session, see Phase 4): F11 / button toggles
  windowed (normal resizable window, restyled IN PLACE via `QWindow::setFlags`, no HWND recreate) vs fullscreen
  (window rect = `VdDesktop::coverRect`, monitor + 1 px, never exactly monitor-sized; see [[known-issues]]); I / button toggles `VdDesktopChrome`
  (painted fake icons + taskbar, no shell data). Phase 4: `VirtualDesktopSession` owns one window per monitor
  (controller = starting screen: buttons + chrome; others wallpaper only), windowed = controller only,
  `screenAdded/Removed` -> deferred `syncScreens()`; the session alone decides play/pause (5 s
  `GetSystemPowerStatus` poll, INDEPENDENT source only, + "nothing showing"; active source follows
  WallpaperManager). `VdDesktopChrome` now has a clickable Start menu + two draggable fake windows.
  Pure logic in header-only `VdDesktopModel.h` (`Model`, `shouldPausePlayback`, `planScreenSync`), tested by
  `scripts/tests/VdDesktopTests.cpp` (14 pass) + GUI `VdWindowTests.cpp` (5 pass, real desktop+GL; opt-in `scripts/tests/CMakeLists.txt`). See [[known-issues]].

## Playlists & library

- **LibraryDatabase** — SQLite `.mtv`, schema migrations (current schema **9**;
  `migrateToV8`, `migrateV2toV3` etc.), `matchingItems` always filters by
  `playlist_id`, `loadCategoryParents`, `searchPlaylists`.
- **PlaylistLibrary** — façade over the DB used by UI and wallpaper scope;
  `categoryItemIds` resolves include-subcategories in ONE place; `relocateMedia`,
  `addItemsToCategory`, `closeForCleanup`.
- **PlaylistModel** — ordered `playlist_items` sequence; `advance()`, `setOrder`
  (DB first, one transaction); `isVideoAt` decides mixed-playlist item kind.
  Shuffle Mode lives here too (`shuffledRow`): off by default, set only via
  `PlaylistLibrary::setShuffle`, stored as `library_metadata`
  `shuffle_playlist_<id>` (no schema change; cleared on delete, carried on import).
  UI: `GlToggle` with `:/playlist/shuffle.svg` (`GlToggle::setIcon`, tinted with the
  text color; one dark and one light theme checked by a throwaway-harness grab
  2026-11-27, not in the running app).
- **PlaylistRotation** — triggers (unlock, Windows start, interval); ignores
  image triggers while a video item is current.
- **PlaylistDialog** (+ `PlaylistView` adapter over `GlItemView`) — playlist
  editor, categories combo, Build Category, Find File / Find All.
- **CategoryFilterDialog**, **CategoryItemPickerDialog** — condition-based vs
  selected categories (`category_items` membership, cascade on item removal).
- **FlowDialog** — Wallpaper Flow editor (QGraphicsView; positions in
  `flow_layout`, order in `playlist_items.position`); chrome GL, canvas Qt.
- **MediaRecovery** / **BulkMediaRecoveryDialog** — `searchMany()` single walk,
  path-based cache `g_foundCache`, unreadable-folder counting.
- **MediaPreview** — preview frame, CPU-scaled before upload.
- **WebMediaCache** — downloads/caches web media under `web-cache/`, validates
  (http(s) only, no text/HLS, 2 GB cap, images must decode). File-name rules
  (extension kept when shortening, Windows device names prefixed `_`) are in
  `WebMediaName.h`; bytes still buffered at `finished` are appended when there was no error.

## Backup, cleanup, cloud

- **BackupManager** → **BackupProvider** (abstract) → **LocalBackupProvider**
  (SHA-256 objects, `.partial` then rename; hashing via `Sha256`, Windows CNG,
  since 2026-11-27: same digests, a hash error fails the operation). Off by default. Worker threads do
  file I/O only; DB work on GUI thread. **BackupWindow** is its UI.
- **CleanupManager** — only code that deletes Motiva data (exact paths inside
  approved roots, rmdir-only for folders). **CleanupWindow** is its UI.
- **CloudManager** — singleton: tool check, encrypted rclone config, accounts,
  `lsjson` browsing, download "plans" (ordered rclone steps), media-only filter
  (`isAllowedMediaName`, GIF = picture). Enforces read-only policy.
- **RcloneRunner** — `RcloneJob`: one async QProcess, JSON-log progress, timeouts,
  Ctrl+C-then-kill cancel, `scrub()` of secrets, error classification.
- **CloudWindow** — GL window: Accounts and Browse pages plus a transfer panel; one connected account
  at a time. Details: `docs/CLOUD_STORAGE.md`.

## Shell & browser integration

- **WindowsShellIntegration** — registers extensions, the CLSID values
  (`Exe`, `Icon`, `Image/Video/OtherExtensions`, `Playlists` REG_MULTI_SZ
  `id|i/v/m|name`, `LastPlaylistId`) read by the shell DLL; startup re-registers.
- **MotivaShell.cpp** (`scripts/shell/`) — `IExplorerCommand` handler: whole-
  selection state, submenu entries (Set as wallpaper / Add to last playlist /
  Add to playlist > ... / Create New Playlist), folders only if they directly
  contain an image; Invoke writes paths to a temp file and starts
  `Motiva.exe --explorer-add`.
- **BrowserIntegration** — writes native-messaging manifest under AppLocalData
  and HKCU `NativeMessagingHosts` (Chrome/Edge/Brave); uninstall removes keys.
- **MotivaBrowserHost.cpp** — relays JSON requests as WM_COPYDATA command 5 and
  replies as command 6; starts Motiva with `--autostart` only for requests that
  need it (not `playlists`/`abort`); answers `ping` itself.

## UI toolkit (GPU-drawn, `GlUi` family)

- **GlUi** — `GlCanvas` (one `QOpenGLWidget`, animated GLSL background), items
  `GlPanel/GlLabel/GlButton/GlToggle/GlSlider/GlDropdown/GlTreeDropdown/
  GlTextInput/GlScrollBar/GlPreview/GlProgressBar/GlItemView`; `GlItemView` is
  model-driven and paints via `QStyledItemDelegate`.
- **Open dropdown lifetime (verified by test)** — `GlCanvas::unregisterItem`
  (`scripts/src/GlUi.cpp`, ~line 953) clears `m_popup` when the unregistered item
  is the open popup (`if (m_popup == item) m_popup = nullptr;`), so a dropdown
  destroyed while its list is open no longer leaves a dangling popup pointer.
  Regression test: `scripts/tests/GlDropdownTests.cpp`,
  `destroyingAnOpenDropdownClearsThePopup` (failed before the fix, passes after;
  GlDropdownTests 7 passed, 0 failed). The live app was NOT run; this is test-only evidence.
- **GlWindow** — borderless utility-window base, title strip, `GlStack` layout,
  shared delegates (`GlTextDelegate`, `GlCheckRowDelegate`, `GlTableDelegate`).
- **GlPopups** — `GlMenu` (QMenu-shaped) and `GlMessageBox` (`getText`, `getItem`).
- **GlColor** — `GlColorDialog`, `GlSwatchButton`.
- **Theme / ThemeCustomization** — palette tokens; ONE global accent
  (`Theme::setAccent` sets an accent override on all 4 themes; hover/pressed/
  soft/text-on-accent derived, accent nudged to >=3:1 vs window bg); 12 presets;
  `ThemeEditorDialog` = "Accent Color" chip picker (+custom, live preview,
  Apply/Cancel; built, not runtime-verified); `Theme::tintedIcon` (cached).
- **NotificationManager** — single routing point for toasts (`ToastHost`) and
  desktop notifications; de-duplication and flood guard.
- **MotivaToolTip** — one app-level tooltip popup replacing Qt's tip label.

Related: [[architecture]] · [[data-flow]] · [[project-structure]]

## Occlusion (added 2026-12-04, see data-flow §10)

- `OcclusionRegion.h`: pure rect subtraction and playback-mode policy.
- `OcclusionMonitor`: window classification, coverage, event hooks.
- `VideoPlayer::setOcclusionMode`, `D3DWallpaperRenderer::setOccluded`, `WallpaperWindow::setOccluded`.
- 2026-12-05: `Occlusion::clipRects`; renderer `setOccluded(covered, clip, presentRemembered)` and workload counters;
  `WallpaperManager::onDisplayTopologyChanged`; `AttachToDesktop` takes the monitor rect.

## Workspace layout storage (D-010, 2027-01-01)

- `workspace/LayoutPersistence` + `WorkspaceRecoveryManager`: SQLite file `workspace-layout.db` (not `.mtv`),
  app id "MTWL", schema v1, checksum, temp-build + read-back + swap; backups, last-known-good, quarantine.
  Built only with `MOTIVA_ENABLE_WORKSPACE` (default OFF). No production code calls `save()` yet.
  Design: `new-feature/DATA_MODEL.md`, `PERSISTENCE_AND_RECOVERY.md`.
- Verified 2027-01-01 (Qt 6.12.1 MSVC): persistence, recovery, corruption, upgrade-drill tests pass; app builds
  with the flag ON; tests using these sources need `Qt6::Sql` and `QTEST_GUILESS_MAIN`.
