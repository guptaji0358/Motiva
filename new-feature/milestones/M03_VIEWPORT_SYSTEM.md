# M03 — Multi-monitor viewport system

**Status (2026-12-16):** T01-T06 done; T07 partial (resolution and DPI PASS; unplug and primary change NOT RUN). G3 closed by user 2026-12-15. ViewportInputController out of scope for v1 (D-021).

## Objective
Track monitor topology, maintain per-monitor viewport records, implement the mode switch (independent /
connected / hybrid) for Motiva-owned rendering, and handle DPI and resolution changes — with **one
shared native icon layout** as the constraint from MULTI_MONITOR_DESIGN §3.

## Scope
- `MonitorTopologyManager`, `MonitorViewportManager`, `ViewportCamera` (pure), `ViewportModeController`,
  `IndependentViewportController`, `ConnectedViewportController`, `ViewportInputController` (tray and
  keyboard only).
- Topology diff, debounce, stable monitor IDs (R-07).
- Reconciler hook for topology changes (no automatic native writes, D-017).

## Out of scope
- Per-monitor native icon layouts (infeasible, L-02).
- Ambient rendering changes (M05). M03 emits viewport state; M05 draws.

## Prerequisites
- M02 complete. Q-04 answered (what "independent" means). E-06 result recorded (monitor origin).
- At least two monitors available for I4, or `NOT RUN`.

## Expected source files (new)
- `scripts/include/workspace/viewport/*.h`, `scripts/src/workspace/viewport/*.cpp`
- `scripts/tests/WorkspaceViewportTests.cpp`, `WorkspaceTopologyTests.cpp`
- Edit: `WallpaperManager.h/.cpp` — **add only** a topology signal forwarder if needed (no behaviour
  change); document the diff.

## Exact tasks
- [x] **T01 ViewportCamera (pure).** Pan/zoom clamp, aspect, bounds. Tests.
  - **Result (verified 2026-12-14):** `WorkspaceViewportTests` 17 passed, 0 failed, 0 skipped (Qt 6.12.1, mingw1510 GCC 15.1.0, Release).
  - Files: `scripts/include/workspace/viewport/ViewportCamera.h`, `scripts/src/workspace/viewport/ViewportCamera.cpp`, `scripts/tests/WorkspaceViewportTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Started ahead of the M02 gate on the user's explicit instruction (2026-12-14). M02-T05 and T07 still open.
  - Not in the main build: `CMakeLists.txt` `MOTIVA_ENABLE_WORKSPACE` list not yet extended (T01 is test-only).
- [x] **T02 MonitorTopologyManager.** Wraps `QGuiApplication::screens()`; `TopologyDiff`; debounce 500 ms
  (measure, adjust). Tests with injected screen lists.
  - **Result (verified 2026-12-14):** `WorkspaceTopologyTests` 14 test functions passed, 0 failed, 0 skipped (plus initTestCase/cleanupTestCase pass) (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Run via `QTEST` XML log; exit code 0.
  - Files: `scripts/include/workspace/viewport/MonitorTopologyManager.h`, `scripts/src/workspace/viewport/MonitorTopologyManager.cpp`, `scripts/tests/WorkspaceTopologyTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Pure: `notify(snapshot, nowMs)` holds a pending snapshot, `poll(nowMs)` commits after 500 ms quiet, `flush()` commits now. Duplicate IDs collapse (first wins). Diff covers added, removed, changed (origin, resolution, DPI) and primary swap.
  - Not done here: the Qt glue that feeds `QGuiApplication::screens()` into `notify` is not wired (no `QtGui` in the tested unit); the 500 ms value is not measured on hardware (T07 scope).
- [x] **T03 MonitorViewportManager.** Per-monitor viewport record; independent state survives topology
  changes; persistence fields in DATA_MODEL.
  - **Result (verified 2026-12-14):** `WorkspaceViewportRecordsTests` 12 passed, 0 failed, 0 skipped (10 test functions plus initTestCase/cleanupTestCase) (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Text log via `-txt`, exit code 0. One fixture was corrected during the run (a test surface wider than the bounds pinned the centre, which is correct clamp behaviour); no source change was needed.
  - Files: `scripts/include/workspace/viewport/MonitorViewportManager.h`, `scripts/src/workspace/viewport/MonitorViewportManager.cpp`, `scripts/tests/WorkspaceViewportRecordsTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Behaviour: one `MonitorViewportRecord` (a `ViewportCamera` plus `connected`) per stable monitor ID. `sync(screens)` adds default records for new IDs, sets the surface on known IDs (re-clamping the centre only if it falls outside the bounds; zoom kept), and marks absent IDs disconnected without deleting them.
  - Persistence fields (DATA_MODEL, text format): header line `motiva-viewport-records 1`, then one line per monitor: `record monitorId=<esc> centerX=<n> centerY=<n> zoom=<n> surfaceWidth=<n> surfaceHeight=<n>`. IDs escape `%`, space, `=`, CR and LF. Numbers use 17 significant digits. Surface 0 means never set.
  - Recovery: a malformed record line (missing, duplicate or unknown field, non-finite or non-positive zoom, negative size, bad escape) resets that monitor to the default viewport (centred on bounds, zoom 1.0). A bad header resets every connected monitor. The recovery returns a `RestoreReport` with the counts.
  - Not done here: no Qt glue or file I/O (the caller owns the layout file); no icon or shell code. The `MonitorViewportManager` is not in the main build yet.
- [x] **T04 ViewportModeController.** Mode switch with no icon writes (asserted by a fake controller in tests).
  - **Result (verified 2026-12-14):** `WorkspaceModeTests` 8 passed, 0 failed, 0 skipped (6 test functions plus initTestCase/cleanupTestCase) (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Text log via `-txt`, exit code 0. Same run of the existing suites, unchanged: `WorkspaceViewportTests` 17 passed, `WorkspaceViewportRecordsTests` 12 passed, `WorkspaceTopologyTests` 16 passed.
  - One fixture was corrected during the run: a 1920-px surface at zoom 1.5 shows more than the 1000-unit bounds, so the clamp correctly pinned the centre. The test surface is now 800x400. No source change was needed.
  - Files: `scripts/include/workspace/viewport/ViewportModeController.h`, `scripts/src/workspace/viewport/ViewportModeController.cpp`, `scripts/tests/WorkspaceModeTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Behaviour: `ViewportMode` is Independent, Connected or Hybrid. `setMode` returns false for the same mode and never calls `IconWriter`. Leaving Independent snapshots the records (`MonitorViewportManager::serialize`) in memory. Entering Independent restores that snapshot against the committed topology. `notifyTopology`/`pollTopology` use the M03-T02 debounce and sync the records on commit. The controller also owns a shared `ViewportCamera` for Connected/Hybrid; its maths is T05.
  - Tests: every ordered mode pair gives zero `IconWriter` calls. Records survive a Connected/Hybrid round trip. A debounced topology change writes no icons. A monitor unplugged while Connected keeps its record after the switch back.
  - Not in the main build (test-only, like T01 to T03). `IconWriter` is an abstract interface only; no implementation exists here.
- [x] **T05 Connected mode math.** Shared rectangle across monitors; monitor-local offset conversion.
  - **Result (verified 2026-12-14):** `WorkspaceConnectedTests` 13 passed, 0 failed, 0 skipped (11 test functions plus initTestCase/cleanupTestCase) (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Text log via `-txt`, exit code 0.
  - Files: `scripts/include/workspace/viewport/ConnectedLayout.h`, `scripts/src/workspace/viewport/ConnectedLayout.cpp`, `scripts/tests/WorkspaceConnectedTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Behaviour: shared space is the union bounding box of the connected monitors, origin (0,0) at its top-left, device pixels. Each monitor is the half-open rectangle `[origin, origin + size)`. `toLocal(shared)` returns the monitor ID and local offset, or nullopt on a gap or outside. `toShared(id, lx, ly)` is the inverse, nullopt for an unknown ID or an out-of-range local point. `sharedBounds()` gives inclusive `WorkspaceBounds` for a `ViewportCamera` over the shared rectangle. Duplicate IDs collapse (first wins); zero-size monitors are ignored.
  - Tests: two side-by-side monitors span 1600x600; origins relative to the union (negative-x secondary); every point on each monitor maps to its local offset; gap and outside points rejected; L-shaped layout rejects the empty corner; exact round trip local to shared to local for every local point, and shared to local to shared for every mapped point; shared camera clamps inside the union.
  - Not done here: not in the main build (test-only, like T01 to T04). Not wired to `ViewportModeController` (its shared camera is unchanged). Connected mode is not applied to shell icons (no writes).
- [x] **T06 Independent mode (ambient-only).** Viewport records drive only `AmbientScene` input (M05 interface
  stubbed in M03).
  - **Result (verified 2026-12-14):** `WorkspaceIndependentTests` 10 passed, 0 failed, 0 skipped (9 test functions plus initTestCase/cleanupTestCase) (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Text log via `-txt`, exit code 0. Same build, unchanged suites: `WorkspaceModeTests` 8 passed, `WorkspaceViewportRecordsTests` 12 passed, `WorkspaceViewportTests` 17 passed, `WorkspaceTopologyTests` 16 passed, `WorkspaceConnectedTests` 13 passed.
  - Files: `scripts/include/workspace/viewport/IndependentViewportController.h`, `scripts/src/workspace/viewport/IndependentViewportController.cpp`, `scripts/tests/WorkspaceIndependentTests.cpp`; registered in `scripts/tests/CMakeLists.txt`. Edit (additive only): `MonitorViewportManager` gains `monitorIds()` so the controller can enumerate records.
  - Interface: `AmbientSceneSink` (abstract; `setViewport(monitorId, ViewRect)`, `removeViewport(monitorId)`) is the M05 stub. `IndependentViewportController` feeds only through it. `syncAll()` sends what changed since the last call and removes disconnected or unknown monitors. `recordChanged(monitorId)` updates only that monitor's entry. Outside Independent mode nothing is fed, and existing entries are removed.
  - Tests: feeds connected monitors only; sink gets the record's visible rect; unchanged records not resent; one record change touches only that monitor; unplugged monitor is removed and not fed; replug resumes feeding; Connected/Hybrid feed nothing and clear the sink; every mode switch makes zero `IconWriter` calls (fake).
  - Not done here: `AmbientScene` itself is not implemented (M05). No Qt glue. Not in the main build (test-only, like T01 to T05). `WallpaperManager` untouched.
- [~] **T07 Live topology test (I4).** Unplug/replug, resolution change, DPI change, primary change.
  Record outcomes; `NOT RUN` where hardware missing.
  - **Result (2026-12-14, read-only run; no system change made):** the topology was read only. Scenarios: unplug/replug NOT RUN; resolution change PASS (below); DPI change PASS (below); primary change NOT RUN. (The original read-only run had no PASS/FAIL; the later entries record the changed scenarios.)
  - **Resolution-change scenario: PASS (2026-12-14, user-approved resolution change on `\\.\DISPLAY1` only).** Original mode 1920x1080 60 Hz 32 bpp at (0,0). Changed with `ChangeDisplaySettingsEx` to 1600x900 60 Hz 32 bpp (a listed mode); the result was 0 (DISP_CHANGE_SUCCESSFUL) and the screen list was read after a fixed 3 s wait (no WM_DISPLAYCHANGE listener used). Restored to 1920x1080 60 Hz 32 bpp at (0,0) with `ChangeDisplaySettingsEx` (rc 0); the restored list matches the original (1920x1080 physical, 125%, primary, origin 0,0).
    - Before: `\\.\DISPLAY1` primary, rect (0,0) 1920x1080, DPI 120 = 125% (per-monitor-v2 awareness).
    - After change: `\\.\DISPLAY1` primary, rect (0,0) 1600x900, DPI 96 = 100%. Observation: Windows reported 100% scale at 1600x900 during the change; scale returned to 125% on restore. The DPI change was not requested and is recorded only as observed.
    - Restored: `\\.\DISPLAY1` primary, rect (0,0) 1920x1080, DPI 120 = 125%. Matches before.
    - Not covered: the app-side reaction (`QGuiApplication::screens()` signal and the 500 ms debounce) is not wired, so only the OS-level change and restore were verified.
  - **DPI-change scenario: PASS (2026-12-14, user-requested scale change on `\\.\DISPLAY1` only, via Settings > System > Display > Scale).** Scale was changed through the Windows UI, not a registry edit, and nothing else was changed. Resolution, primary monitor and cabling were not touched.
    - Before: `\\.\DISPLAY1` primary, 1920x1080 physical at (0,0), DPI 120 = 125% (per-monitor-v2 awareness). Settings showed "125% (Recommended)".
    - Changed to 100% (no sign-out prompt). Waited 10 s, then read again: `\\.\DISPLAY1` primary, 1920x1080 at (0,0), DPI 96 = 100%. This matches the resolution-scenario observation (Windows at 100% during that change), and the DPI-change scenario confirms that the 100% reading is real.
    - Restored to 125% (Recommended) in Settings; waited 10 s, then read again: DPI 120 = 125%, 1920x1080 at (0,0), primary. Matches before. `LogPixels` under `HKCU\Control Panel\Desktop` was not read after restore, only the per-monitor DPI.
    - Not covered: the app-side reaction (`QGuiApplication::screens()` / `WM_DPICHANGED`) is not wired, so only the OS-level change and restore were verified. Unplug/replug and primary change remain NOT RUN.
  - Earlier note above said logical rect 1536x864; that was a DPI-virtualised reading. The per-monitor-aware reading today is rect 1920x1080 at 125%.
  - **Monitor list seen (1 monitor):** `\\.\DISPLAY1`, primary = yes, handle 0x10001, physical 1920x1080 at 60 Hz, logical (DPI-scaled) rect 1536x864 at origin (0,0), scale 125% (`GetDeviceCaps` LOGPIXELSX = 120 under per-monitor DPI awareness; system DPI 120). Note: a DPI-unaware query reported 96 DPI / 100% for the same monitor, because Windows virtualises the coordinates for unaware processes. Measurements must use per-monitor awareness.
  - **Why NOT RUN:** the machine has one monitor, so unplug/replug and primary swap need a second display that is not present. Resolution and DPI changes alter system display settings, which need the user's explicit approval; none was made. Unit tests (T02 `WorkspaceTopologyTests`) cover the diff logic, but they do not prove the live `QGuiApplication::screens()` signals; that Qt glue is still not wired.
  - **Measured value still open:** the 500 ms debounce has not been measured on hardware (needs the wired Qt glue and a real event; not done here).
  - **To close T07:** user approval plus a second monitor (or a sign-off to change resolution/DPI on this display), then run the four scenarios and record PASS/FAIL with the monitor list before and after each change.

## Expected results / acceptance
- U-tests green. Mode switch test asserts zero shell write calls.
- I4 recorded per scenario (PASS/FAIL/NOT RUN).
- Existing `WallpaperManager` behaviour unchanged (R1 regression + manual check of attach on each monitor).

## Test cases
Topology: add, remove, primary swap, identical IDs, DPI change, resolution change, sleep/resume (simulated
by event injection), duplicate events debounced.

## Technical risks
- Monitor ID collisions (R-07). Shell origin shifts (O-MON-3). Hybrid switch accidentally writing icons (guard by tests).

## Definition of done
- Tests green; I4 recorded; MULTI_MONITOR_DESIGN updated with measured values; DECISIONS updated for Q-04.

## Recovery / rollback
- Viewport records are advisory. Corrupt → reset to primary default; no effect on icons.
- Mode switch is reversible (switch back restores records kept in memory and in the layout file).

## Component dependencies
ViewportModeController → MonitorTopologyManager, MonitorViewportManager, ViewportCamera. Controllers do
not touch shell adapters.

## Dependencies on subsequent milestones
M04 uses the viewport-aware placement (which monitor's area a region belongs to). M05 consumes
`AmbientScene` from viewport records.
