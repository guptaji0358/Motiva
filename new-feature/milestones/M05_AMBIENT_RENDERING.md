# M05 — Ambient visual rendering

**Status (2027-01-01):** T01-T04 implemented; overlay seen live 2026-12-31 (gate on and off); T05 partial; T06 partial (left-click only). NOT RUN: C2-C6, detach, video, Binary Rain. D-019 option A accepted (overlay stays hidden under video). G3 closed, G4 closed on fallback.

## Objective
Draw the workspace ambient layer (backgrounds, region outlines, labels) behind the native icons using
the existing wallpaper windows, without changing icon rendering, hit-testing, or selection.

## Scope
- `AmbientSceneEngine` (pure): per-monitor `AmbientScene` from viewports and regions.
- `IAmbientSceneSink` interface; `WorkspaceVisualCoordinator` connects it to existing wallpaper windows.
- Minimal, additive change in `WallpaperManager` / `D3DWallpaperRenderer` to accept an *optional* scene
  overlay (drawn before any existing video frame or on its own when no video is set).
- Preserve play/pause policy of existing wallpaper.

## Out of scope
- Replacing the wallpaper video pipeline. Binary Rain (untouched, do not depend on it).
- Any drawing over icons. Any top-most windows (product rule: no fake fullscreen).

## Prerequisites
- G3 (M03) and G4 (M04) for region data; M02 for pure scene engine.
- Explicit user OK on the default visual style (colours, label font) — open question.

## Expected source files
- New: `scripts/include/workspace/ambient/AmbientSceneEngine.h`, `IAmbientSceneSink.h`,
  `WorkspaceVisualCoordinator.h`, src counterparts, `scripts/tests/WorkspaceAmbientTests.cpp`.
- Modified (minimal, documented in CHANGELOG): `WallpaperManager.h/.cpp`, `D3DWallpaperRenderer.h/.cpp`,
  `WallpaperWindow` (sink wiring only).

## Exact tasks
- [x] **T01 AmbientSceneEngine (pure).** Scene from viewport + regions + monitor geometry. Tests.
  - Files: `scripts/include/workspace/ambient/AmbientSceneEngine.h`, `scripts/src/workspace/ambient/AmbientSceneEngine.cpp`,
    `scripts/tests/WorkspaceAmbientTests.cpp` (registered in `scripts/tests/CMakeLists.txt` as target `WorkspaceAmbientTests`).
  - Output per monitor: `AmbientScene` with the visible rect in workspace units, and each intersecting region as
    `{id, label, outline}`. Outline is in monitor-local pixels: `(wx - view.x) * zoom`, edges rounded with `std::lround`,
    clipped to the view. Regions touching the view only at an edge are absent. A monitor with no viewport record gives an
    empty scene (`hasViewport == false`), not an error. Labels are copied unchanged.
  - Verified: Qt 6.12.1 MinGW kit build of `WorkspaceAmbientTests` only, run with QTest. Result: 7 test functions
    (regionFullyInsideViewIsNotClipped, regionPartlyVisibleIsClippedToView, regionClippedOnFarEdgeKeepsOnlyVisiblePart,
    regionOutsideAllViewsIsAbsent, monitorWithoutRecordGivesEmptyScene, buildScenesCoversEveryMonitorOnce,
    labelPassesThroughUnchanged). QTest totals: `Totals: 9 passed, 0 failed, 0 skipped, 0 blacklisted`
    (the 9 = 7 test functions + initTestCase + cleanupTestCase).
  - Status: **unit tests only, not in the main build.** No drawing, no Qt GUI, no Win32, no changes to
    `WallpaperManager` or `D3DWallpaperRenderer`. Not pushed.
- [x] **T02 Sink interface and null sink.** Tests that null sink = current behaviour.
  - Files: `scripts/include/workspace/ambient/IAmbientSceneSink.h` (`setScene(AmbientScene)`, `removeScene(monitorId)`),
    `scripts/include/workspace/ambient/NullAmbientSceneSink.h` (header-only, no-op, `final`; no `.cpp` needed),
    `scripts/tests/WorkspaceAmbientSinkTests.cpp` (registered in `scripts/tests/CMakeLists.txt` as target `WorkspaceAmbientSinkTests`).
  - Tests: null sink accepts every call and leaves the scene unchanged; counting fake counts calls exactly; a fixed
    4-tick sequence (two monitors, pan/zoom, unplug and replug of one monitor) run through a pipeline with a null sink and
    with no sink gives identical engine output and identical ordered calls to the other component. The counting fake sees
    7 `setScene` calls and 1 `removeScene` (for the unplugged monitor) on that sequence.
  - Verified: Qt 6.12.1 MinGW kit (GCC 15.1.0), this target only, run with QTest. Result:
    `Totals: 9 passed, 0 failed, 0 skipped, 0 blacklisted` (7 test functions + initTestCase + cleanupTestCase).
    `WorkspaceAmbientTests` (T01) rebuilt and still `Totals: 9 passed, 0 failed, 0 skipped, 0 blacklisted`.
  - Status: **unit tests only, not in the main build.** No Qt GUI, no Win32, no shell writes. `WallpaperManager`,
    `D3DWallpaperRenderer` and `WallpaperWindow` are untouched (T03/T04 still need approval). Not pushed.
- [x] **T03 Renderer hook (partly met: no drawing under video).** CPU-composed still frame chosen, DComp path
  not measured (decision D-019 in DECISIONS). No new dependency. Additive and default-off.
  - Files: `scripts/include/workspace/ambient/AmbientOverlayGeometry.h` (pure: `overlayIsDrawable`,
    `clipToSurface`), `scripts/include/workspace/ambient/AmbientOverlayCanvas.h` (QtGui only:
    `buildAmbientCanvas`, Format_RGB32 background, region outlines, labels), `scripts/include/D3DWallpaperRenderer.h`
    and `scripts/src/D3DWallpaperRenderer.cpp` (`setAmbientOverlay(shared_ptr<const AmbientScene>)`, render-thread only,
    `rebuildAmbientFrame()`, hook in `presentFrame()` and `resize()`), `scripts/tests/WorkspaceAmbientOverlayTests.cpp`
    (target `WorkspaceAmbientOverlayTests`, registered in `scripts/tests/CMakeLists.txt`).
  - Not touched: `WallpaperManager.h/.cpp` (no forwarding: `WallpaperWindow` owns the renderer and is not in the
    allowed file list, so the forwarding path belongs to T04), Binary Rain files, `WallpaperWindow`, coordinator.
  - Default-off: `setAmbientOverlay(nullptr)` with no overlay set only resets two empty pointers; no present, no
    resize work, no playback change. Attach, Explorer restart and play/pause code paths are unchanged.
  - Behaviour with a scene: the overlay is presented as a still only while no video frame has been shown
    (`m_videoFrameSeen`). Once video is shown, the overlay is stored but NOT drawn (limitation, see D-019).
  - Tests (Qt 6.12.1 mingw1510, Release, offscreen): `WorkspaceAmbientOverlayTests` 12 passed, 0 failed (geometry,
    null/size guards, background, outline strokes, edge clipping, determinism; plus the timing measurement, see D-019:
    1920x1080 median 2255 us, 3840x2160 median 7527 us). Full app build `Motiva` 73/73, exit 0, no warnings from
    `D3DWallpaperRenderer.cpp`.
  - Regression run, standalone test targets in `scripts/tests` (offscreen, same kit): BinaryRain 26, WebMediaName 29,
    DesktopScaling 11, VdDesktop 14, VideoPlayerRain 26, BackupHash 12, PlaylistShuffle 17 (all pass); Workspace*
    suites 386 passed, 0 failed, 5 skipped (WorkspaceConflict; includes the M05 ambient suites 9 + 9 + 12). Exact
    totals of the runs above: 522 passed, 0 failed from these, 5 skipped, plus PerfIntelligenceTests 1 passed / 1 failed.
  - `PerfIntelligenceTests`: 1 passed, 1 FAILED in `initTestCase`. Cause: `scripts/tools/mock-perf/make_profiles.py`
    cannot read `dev_private_key.pem` in this worktree (environment file, not touched by this change). The 88 cases
    behind it did not run.
  - NOT RUN, with reasons: `VdWindowTests` (real desktop and OpenGL windows), `OcclusionTests` (shows test windows on
    the desktop), `NativeBridgeTests` (opt-in Rust build, not built here). Live wallpaper, DComp timing, and visual
    check of the overlay on a real desktop: NOT RUN, requires T05 approval.
  - Status: unit tests and build verified; desktop behaviour not verified. Not pushed.
- [x] **T04 Coordinator wiring (partly met: no production binding yet).** Routes per-monitor scenes to the sink bound to the same stable monitor ID.
  - Files: `scripts/include/workspace/ambient/WorkspaceVisualCoordinator.h`, `scripts/src/workspace/ambient/WorkspaceVisualCoordinator.cpp`
    (pure: `bindSink`, `unbindSink`, `deliver` returning `{delivered, unmatched, removed}`; monitors without a sink are skipped;
    a monitor that leaves the scene list gets one `removeScene`), `scripts/tests/WorkspaceVisualCoordinatorTests.cpp`
    (target `WorkspaceVisualCoordinatorTests`, registered in `scripts/tests/CMakeLists.txt`), and minimal sink wiring in
    `scripts/include/WallpaperWindow.h` and `scripts/src/WallpaperWindow.cpp`: `WallpaperWindow` implements `IAmbientSceneSink`,
    accepts only scenes whose `monitorId` equals `setAmbientMonitorId()`, and forwards via a queued call to
    `D3DWallpaperRenderer::setAmbientOverlay`. A scene that arrives before renderer initialize() is re-sent after it.
  - Default-off: with no monitor ID set (default) every scene is ignored; with no scene delivered nothing is sent to the renderer.
    `WallpaperManager`, Binary Rain, video drawing and the play/pause policy are untouched.
  - NOT wired in production (open): no code sets a window's monitor ID or creates a `WorkspaceVisualCoordinator`, because the app
    has no stable monitor-ID source (`MonitorTopologyManager` is not fed from `WallpaperManager`). Binding is for T05 with approval.
  - OPEN, not decided, not fixed: the overlay stays hidden while a video is showing (T03 limitation, D-019). The user decides this.
  - Verified (Qt 6.12.1 / mingw1510, Release, scratch build outside the repo, offscreen, QT_QPA_PLATFORM=offscreen):
    - Full app target `Motiva` builds: 73/73 steps, exit 0 (includes the WallpaperWindow change).
    - `WorkspaceVisualCoordinatorTests` 16 passed, 0 failed (14 test functions + initTestCase + cleanupTestCase).
    - Ambient suites: `WorkspaceAmbientTests` 9, `WorkspaceAmbientSinkTests` 9, `WorkspaceAmbientOverlayTests` 12, all pass.
    - Other standalone suites, same build: BinaryRain 26, WebMediaName 29, DesktopScaling 11, VdDesktop 14, VideoPlayerRain 26,
      BackupHash 12, PlaylistShuffle 17 (all pass). All `Workspace*` suites, 24 executables: 402 passed, 0 failed, 5 skipped
      (WorkspaceConflict). The 402 includes the 16 coordinator tests and the 33 ambient tests.
    - Exact totals of this run: 537 passed, 0 failed, 5 skipped (135 standalone + 402 Workspace*).
  - NOT RUN, with reasons: `VdWindowTests` (real desktop and OpenGL windows), `OcclusionTests` (shows test windows on the desktop),
    `NativeBridgeTests` (opt-in Rust build), `PerfIntelligenceTests` (not re-run here; failed in T03 on `dev_private_key.pem`),
    live wallpaper and visual check of the overlay on the desktop (T05, needs approval).
  - Status: unit tests and build verified; desktop behaviour not verified. Not pushed.
- [ ] **T05 Regression (R1 + manual).** Set wallpaper video, Binary Rain untouched check, attach/detach,
  Explorer restart. Record.
  - **Run 2026-12-14 (partial, stopped early). Overall: NOT COMPLETE.**
  - Build: worktree `out/build/Motiva.exe` built OK (Qt 6.12.1 / mingw1510, Release, target `Motiva`, 73/73,
    SHA256 `7BB47839...`). Not deployed; no `windeployqt` output in `out/build`.
  - Baseline (read-only): Windows wallpaper `HKCU:\Control Panel\Desktop` = `...\Walpapers\anime_wallpaper_ai_reconstructed_4k.png`,
    WallpaperStyle 10. Motiva running from main repo `out\deployment\resources\bin\Motiva.exe` (PID 7304,
    SHA256 `B79D7AC8...`), still-image "Anime" playlist rotating every 60 s, `playbackMode= 0`.
    Desktop icons: 24 recorded (scratch `baseline-icons.json`, LVM read-only dump).
  - Step 1 Baseline: PASS.
  - Step 2 Video playback / play-pause policy: NOT RUN. Reason: no video set; the run stopped after step 1 (see below).
  - Step 3 Binary Rain path: NOT RUN. Reason: same as step 2; Binary Rain tests covered by unit suites only.
  - Step 4 Attach / detach / re-attach: NOT RUN. Reason: no GUI-driven detach was attempted.
  - Step 5 Explorer restart: NOT RUN. Reason: stopped before the restart.
  - Step 6 Overlay: NOT RUN. Reason: no code path in the app sets a monitor ID or creates the coordinator (T04 open item).
  - Attempted swap to the worktree build: stopped PID 7304 and launched `out/build/Motiva.exe`. It exited at once
    (no Qt DLLs beside it, no `windeployqt` output). **Restored** the original build by launching
    `out\deployment\Motiva.exe` (root launcher, child `resources\bin\Motiva.exe`, SHA256 `B79D7AC8...` unchanged).
    Log: attach 125 ms, "Wallpaper Active - file.png", playbackMode 0.
    Restart outage (kill to relaunch) about 3 min of the original app: 22:41:54 to 22:44:04.
  - Step 7 Restore: PASS for the app. The original build runs again. Icon list after the run: 24/24 identical
    positions to baseline (scratch `after-icons.json`), no icons moved. Windows wallpaper registry value unchanged
    (never edited).
  - **Second attempt (2026-12-14, user said "Deploy and retry").** `rclone.exe` copied from the main repo
    (git-ignored, not committed). `cmake --build out/build --target deploy` OK (exit 0) into `out/deployment`
    of this worktree. Original stopped (PID 15252/7304 chain), worktree build started as PID 9888 from
    `out\deployment\Motiva.exe`. Startup log OK: video-free still playlist restored, `mainWindowReady` 3333 ms.
    - Step 2 video playback / play-pause: NOT RUN. Reason: no video set; setting one changes the user's
      library, not done without a clear flow choice.
    - Step 3 Binary Rain: NOT RUN. Reason: not reached; covered by unit suites only.
    - Step 4 attach/detach/re-attach: NOT RUN. Reason: detach needs the GUI; not done.
    - Step 5 Explorer restart: **NOT RUN (precondition not met).** `explorer.exe` killed 22:48:03.50, new explorer
      started 22:48:04; `TaskbarCreated` received 22:48:07.32 (3.8 s). The worktree launch never attached: startup
      re-applies the wallpaper only on a new Windows session with `wasWallpaperActive` (`MainWindow.cpp:525-536`),
      and the log said "new Windows session since last run: false". With no attach, `onExplorerRestarted()`
      (`WallpaperManager.cpp:623`) returns silently, so there was no reattach to measure. Test needs an explicit
      attach through the app's apply flow before the restart. Reattach time not measured.
      Also logged: `RecoveryState` atomic replace failed `GetLastError=5`, previous session `frames not advancing`.
    - Step 6 overlay: NOT RUN. Reason: no code path sets a monitor ID or creates the coordinator (T04 open item).
    - Step 7 restore: PASS. Original build restored from `out\deployment\Motiva.exe` (PID 10936,
      `resources\bin\Motiva.exe`). Icons 24/24 identical to baseline after the run.
  - Overall T05: NOT COMPLETE. Step 5 NOT RUN (precondition: wallpaper must be attached first); steps 2-4 and 6 NOT RUN.
    Video-under-overlay behaviour is untouched; still the user's decision (D-019).
  - **Run 2026-12-25 (read-only baseline, no desktop change). Overall T05: NOT RUN (steps 2-6).**
    - Baseline observed as in T06 above. Motiva was not running, so no attach, detach or video step could start from the current state.
    - Step 2 video playback / play-pause: NOT RUN. Needs a video set in the app, which changes the user's library; no video chosen.
    - Step 3 Binary Rain: NOT RUN. Needs the app running; covered by unit suites only.
    - Step 4 attach / detach / re-attach: NOT RUN. Needs the app launched and driven through its GUI; not started, to keep the desktop as found.
    - Step 5 Explorer restart: NOT RUN. The lead's constraint says no Explorer restart unless T06 defines one; T06 does not. Also no attach exists to re-verify (precondition from the 2026-12-14 run).
    - Step 6 overlay: NOT RUN. No production binding (T04 open item) and the overlay stays hidden under video (D-019).
    - Step 7 restore: not needed (nothing changed; wallpaper and Motiva state as found).
- [ ] **T06 Hit-test check.** Manual: icon click, selection rectangle, right-click menu, drag works
  identically with ambient layer on vs. off. Record as PASS/FAIL with notes.
  - **Run 2026-12-26 (approved live check, session m05-t05-t06). T05 step 6 and T06: NOT RUN.** Step 1 PASS (wallpaper is still
    PNG, style 10, no video). Production binding present in the running build (merge `576319d`, build 15:57 on 2026-12-26), but
    no product region or viewport data exists; the gate-on/off comparison was already run 2026-12-26 with no overlay and no
    `[Ambient] coordinator bound` line (NOT CONCLUSIVE), so it was not repeated. Flags cleared, Motiva stopped. Details: `EXPERIMENT_LOG.md`.
  - **Run 2026-12-25 (read-only baseline, no desktop change). Overall T06: NOT RUN.**
    - Precondition for the on/off comparison: the ambient layer cannot be turned on in the app. No production code creates
      `WorkspaceVisualCoordinator` or sets a window monitor ID (T04 open item), so there is no "on" state to compare.
    - Baseline observed: Motiva not running (no process). Wallpaper `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png`,
      WallpaperStyle 10, TileWallpaper 0. Explorer PID 6360 started 25-12-2026 20:55:55.
    - No icon click, selection, right-click or drag was performed (not run; no app to test against).

## Acceptance criteria
- Null sink produces identical behaviour (test + manual).
- Hit-testing and selection unchanged (T06 PASS).
- CPU/GPU cost measured; budget set in M06.

## Test cases
Scene geometry unit tests; renderer smoke test (existing `D3DWallpaperRenderer` test harness if present,
else `NOT RUN`); manual T05/T06.

## Technical risks
- Wallpaper regressions (the existing attach logic is fragile — see `decisions.md`). Keep changes
  additive. R-14 Binary Rain coupling.

## Definition of done
- Tests green; T05/T06 recorded; WALLPAPER-related memory in `.claude/memory/` updated in the same change
  (project rule: memory updates with code changes).

## Recovery / rollback
- Ambient scene disabled by flag → sink is null → identical to today. One switch to disable.

## Component dependencies
WorkspaceVisualCoordinator → AmbientSceneEngine, IAmbientSceneSink → WallpaperManager (existing).

## Dependencies on subsequent milestones
M06 performance and compatibility testing.

### Status update 2026-12-25 (after the run)
- T05 steps 2 and 4 PASS at app level; step 3 PASS (Binary Rain panel opened and closed without applying); step 5 Explorer restart run, desktop video visible afterwards; step 6 and T06 NOT RUN.
- Binding: `Claude/m05-wire-coordinator` merged into `feat/occlusion-shuffle-native` as `576319d`; rebuilt at 22:34:02.
- Step 6 and T06 are waiting for region data: production produces no viewport or region records, so the ambient scene is empty even with `workspace/ambientEnabled` on. Decision (2026-12-25): wait for region data.
- T05 and T06 are not DONE.

## Step 6 run (2026-12-26, still playlist image)

- Setup: Motiva playlist "Anime" still frame (file.png, 1 of 25), Wallpaper Active. Flags set in HKCU\Software\Motiva\Motiva\workspace: ambientTestRegions=100,100,300,200; ambientEnabled=true, then false for the comparison. Motiva restarted after each flag change, then Set as Wallpaper clicked.
- Gate on: zoom of top-left desktop (0,0)-(400,300) showed icons only, no visible overlay.
- Gate off: same zoom, no visible difference.
- Result: NOT OBSERVED. No visible overlay in the checked area. Region-to-screen mapping not checked; T06 not run.
- Cleanup: flags removed, Motiva stopped, wallpaper back to anime PNG.
