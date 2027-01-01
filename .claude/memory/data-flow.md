# Data flow and lifecycle

Summarised from the code and the verified runs recorded in the history logs.
Function names are the ones in the current sources; re-check before relying on
exact steps.

## 1. Process start

1. `main()` (`scripts/main/main.cpp`): log handler, single-instance lock.
   - Lock held by another process -> send `WM_COPYDATA` via `InstanceIpc`
     (waits briefly for the listener) and exit. Winner's `InstanceIpc` emits
     `recoverRequested` -> `MainWindow::recoverOrActivate()`.
   - `--after-reset` waits for the lock (factory reset restart).
2. `MainWindow` constructor only builds UI, tray, IPC listener and power
   registration. `InstanceIpc` starts listening first.
3. `main()` shows the window, then `beginDeferredStartup()` ->
   `completeStartup()`: media restore, Windows-session playlist startup,
   Explorer hand-offs, wallpaper re-apply, backup start. IPC requests arriving
   before this are queued (`runAfterStartup`).
4. **Cold starts never auto-attach.** `wasWallpaperActive` is persisted but a
   fresh process waits for an explicit click (2026-09-12 decision). Only
   `WallpaperManager::onExplorerRestarted()` and `recoverOrActivate()` continue
   an attach the *same process* already made.
5. If `RecoveryState` shows an unclean previous exit, a summary is logged.
   `RefreshDesktopBackground()` runs once on a worker when nothing is attached.

## 2. Set as wallpaper (the main path)

1. UI button or IPC/`--set-background` -> `MainWindow::onSetWallpaper()`
   (checks `isUsableVideoSource`) -> `WallpaperManager::setWallpaper()`.
2. `setWallpaper()` snapshots Windows' static wallpaper path into
   `m_wallpaperBaselineAtAttach`, emits `wallpaperActivated` (UI: "Applying...").
3. `attachAllWindows()` starts `WindowsDesktopWallpaper::AttachToDesktop()` on a
   QtConcurrent worker (generation-stamped). Desktop hierarchy not ready ->
   300 ms retry timer, bounded.
4. Attach = find Progman/WorkerW (no spawn-message dance unless not yet tried
   this generation), SetParent, z-order behind `SHELLDLL_DefView`.
5. GUI thread receives the bool. Stale generation -> discarded.
6. Success -> `recommitAfterReparent()` and a 700 ms check of
   `presentedFrameCount`. Advancing frames -> `wallpaperVerified` ("Active").
   Not advancing -> `STALLED`/`NOT ADVANCING`, re-arm retry.

## 3. Explorer restart and external changes

- `TaskbarCreated` (and as a fallback a polled check) -> `onExplorerRestarted()`:
  bumps generation, pre-recovery `DumpFullHierarchy`, re-attaches all windows.
  A missed broadcast is recovered by a second launch (IPC path).
- `WM_SETTINGCHANGE` from Explorer's "Set as desktop background" ->
  `onPossibleExternalWallpaperChange()`: if the path differs from the baseline
  while active, `removeWallpaper()` runs (with `m_active=false` set first, which
  breaks the broadcast feedback loop).

## 4. Playlists and rotation

- `PlaylistModel` owns the ordered sequence (`playlist_items.position`).
  `PlaylistRotation` fires on unlock / Windows start / interval and calls
  `advance()`. Video items are sequenced on end-of-media (loop honoured); image
  items advance on triggers.
- Shuffle changes only WHICH item `advance()` picks (also on removal of the
  current item). Eligible: in scope, on disk, supported; images pass `canRead`.
  No repeats per round (memory-only; reset on restart, deactivation, toggle).
  `advance(false)` stops at round end; `advance(true)` starts a new round.
  Picks at once when enabled on the active playlist, and when
  `onApplyPlaylistToDesktop` activates a different source.
- Category scope is resolved only in `PlaylistLibrary::categoryItemIds`, so the
  view and wallpaper scope agree.
- All DB writes happen on the GUI thread; the library is closed for cleanup via
  `closeForCleanup()`.

## 5. Explorer context menu

1. Registration (`WindowsShellIntegration`): CLSID key values (extensions,
   playlist list `id|i/v/m|name`, `LastPlaylistId`).
2. `MotivaShell.dll` `IExplorerCommand` reads them, computes state for the whole
   selection (single call; no per-file process).
3. Invoke: write paths to a temp file, start `Motiva.exe --explorer-add <id|0> <file>`.
4. `main.cpp` reads and deletes the temp file, forwards via InstanceIpc; the
   app adds items (`"0"` = new playlist; mixed selection -> Mixed playlist) and
   updates `explorerLastPlaylistId`.
Status: the handler is verified with a COM harness on fake shell items;
real Explorer right-click and the Windows 11 top-level menu are NOT verified.

## 6. Browser extension

1. Content script / background (`scripts/extension/`) gathers the media. Chrome launches
   `MotivaBrowserHost.exe` through Native Messaging.
2. Host forwards each compact JSON request as WM_COPYDATA command 5 to the
   running app (starting it with `--autostart` if needed, except `playlists`/`abort`).
3. `MainWindow::onBrowserRequest` handles `playlists`, `chunk`, `abort`, `media`.
   Web files go through `WebMediaCache` into `<AppLocalData>/web-cache/<hash>/`.
   The extension first fetches in the browser (cookies work) and streams base64
   chunks; if that fails, Motiva downloads the URL itself with the page as Referer.
   blob:/data: URLs come from the content script.
4. Replies return as command 6 to the host window passed in WPARAM.
5. Reply lifecycle (implemented 2026-11-19, built, NOT run live): a reply with
   `progress` (`received`, `applying`) is non-final; the extension keeps the
   pending toast and restarts its 2-min idle timeout. For `wallpaper`, the final
   reply is sent by `MainWindow::finishBrowserApply` only on `wallpaperVerified`,
   `wallpaperSuspendedForBattery` (applied but hidden), a definitive
   `errorOccurred` (the retryable "Could not attach" is not final), a newer
   request replacing it, or a 45 s timeout. `playlist` replies after
   `onAddToPlaylistReceived` reports something really added. Stage timings are
   logged as `[Browser][timing]` (Motiva.log) and `[Motiva timing]` (worker console).
   One wallpaper request is tracked at a time. Tests: `node --test scripts/extension/tests`.
   Stale-signal guard (2026-11-21, built NOT yet run live): `beginBrowserApply(path, reply)` stores the request's file;
   `wallpaperVerified`/battery-suspend confirm it only if `m_selectedVideoPath` is that same file, so a stale verify or a manual
   wallpaper change cannot confirm a newer request. Errors still finish it (failure direction is safe). Limits: a playlist request
   with a naming dialog open >120 s hits the extension idle timeout (add still happens); host `SendMessageTimeoutW` 15 s reports
   "not responding" though the request may be delivered later; an unrelated player error can still fail a pending apply.

7a. Still-image apply cost (measured from Motiva.log 2026-11-19, 4K PNG ~1.9 s, 1672x940 ~1.1 s
   apply start -> confirmed; the Motiva side is not 30 s): decode 384 ms (4K) / ~65 ms, D3D init
   ~85 ms, attach ~117 ms, fixed 700 ms frame-verify wait. The image used to be decoded twice
   (preview `loadVideoSource`, then `WallpaperManager::setWallpaper`); `VideoPlayer::loadFile` now
   reuses the frame when path+size+mtime match (`[Media] Reusing decoded still image`; built, NOT
   run live). Browser download/upload time is outside these logs (extension console only).

## 7. Cloud (read-only)

`CloudWindow` -> `CloudManager` builds a download `CloudPlan` (ordered rclone steps,
run one at a time) -> `RcloneRunner` (`RcloneJob`) runs `rclone.exe` with JSON
logs, filtered to media only. Config is an rclone-encrypted file; the password
comes from `RCLONE_CONFIG_PASS` (DPAPI-protected key in QSettings).

## 8. Notifications

Callers fill `Notification` and call `NotificationManager::notify()` -> settings
gate -> de-dup (30 s / 1.5 s cooldown) -> flood guard (8 per 10 s) -> in-app
`ToastHost` and/or `QSystemTrayIcon::showMessage` (desktop-only events when not
foreground).

## 9. Shutdown

Tray Exit -> `onExitRequested()` (clean-exit flag set in `RecoveryState`, detach,
`RefreshDesktopBackground`). `~WallpaperManager` sets `m_shuttingDown` and waits
for the attach watcher. WM_CLOSE minimises to tray by design.

Related: [[architecture]] · [[modules]] · [[known-issues]]

## 10. Desktop occlusion (added 2026-12-04, extended 2026-12-05)

`OcclusionMonitor` (WinEvent hooks; reveal events evaluate at once, others coalesced; 1 s safety timer only while
covered) reports per surface `covered` (work area fully hidden) and `clip` (visible parts of a partly hidden surface,
max 8, else bounding rect). Not covers: windows being moved/resized, windows below the desktop icon host in z-order,
transparent, layered non-opaque, shaped, cloaked. `WallpaperManager` runs it only between `wallpaperVerified` and
re-attach/teardown/battery hide.

Pipeline (what each stage saves): decode = Qt Multimedia, full frame, only paused in `Suspended` (silent, all covered,
after 2 s). Conversion (`toImage` + RGB32) skipped when all covered (`HoldFrames` audible, or suspended). Upload: full
frame, skipped per covered surface. Draw: scissored to `clip`. Present: `Present1` dirty rects (FLIP_SEQUENTIAL).
Still images are never gated or clipped. `MOTIVA_NO_OCCLUSION=1`, `MOTIVA_NO_REGION_CLIP=1` disable.

Uncover ordering: player mode first; if a newer frame is held/converting, renderers do not present their remembered
frame, and a conversion started before the cover is dropped. Limit: the swap chain still holds the old image until the
next present, and DWM shows it as soon as a window moves, so zero stale pixels cannot be guaranteed.

Monitor changes: `WM_DISPLAYCHANGE`/work-area change, debounced 500 ms, rebuilds windows if monitor rects differ;
each window is attached at its own monitor rect (was: whole virtual desktop).

Verified: 239 unit tests; live runs 2026-12-05, one 1920x1080 monitor, Intel UHD, MPEG-4 clip: Win+D, Win+M, minimize,
rapid moves showed wallpaper (about 12 samples/s). Half covered: ~53% of pixels shaded per present, but no clear GPU
% drop. Benchmarks were contaminated by other windows: no valid before/after CPU/GPU numbers. The new build's first
2 s samples read black while the monitor reported covered (cause not identified).
NOT verified: stale/black single frames, gestures, Explorer restart, multi-monitor, hot-plug, mixed DPI, real audio
track, H.264 hardware decode.

## Workspace: positions after an Explorer restart (TASK-032, added 2027-01-01)

- Only with `MOTIVA_ENABLE_WORKSPACE` and `workspace/enabled` (both default off). `ShellWorker` runs
  `PositionRestorer` on its STA thread (2 s tick; no shell call while nothing is recorded).
- Write path: `ShellWorker::applyPositions()` -> verified positions recorded (shell px) in
  `<AppData>/workspace/written-positions` through `IWrittenPositionStore` (adapter over
  `WorkspaceRecoveryManager`). **No production code calls it yet**, so the app records and restores nothing.
- Trigger: `TaskbarCreated` (filter in `main.cpp`) or a failed snapshot. Restores only drifted recorded
  items, max 3 passes. Nothing is written at startup (D-009). Rules: `PositionRestorer.h`.
