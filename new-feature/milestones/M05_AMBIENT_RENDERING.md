# M05 — Ambient visual rendering

**Status:** not started. Blocked by M03 (viewport records) and M04 (region data). The pure scene
engine may start after M02.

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
- [ ] **T03 Renderer hook.** Draw scene in the DComp path or as a CPU-composed frame (decide with
  measurements; record in DECISIONS). No new dependency.
- [ ] **T04 Coordinator wiring.** Connect per-monitor scene to matching `WallpaperWindow`.
- [ ] **T05 Regression (R1 + manual).** Set wallpaper video, Binary Rain untouched check, attach/detach,
  Explorer restart. Record.
- [ ] **T06 Hit-test check.** Manual: icon click, selection rectangle, right-click menu, drag works
  identically with ambient layer on vs. off. Record as PASS/FAIL with notes.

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
