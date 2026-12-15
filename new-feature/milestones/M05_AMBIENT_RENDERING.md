# M05 — Ambient visual rendering

**Status (2026-12-15):** T01-T04 implemented on unmerged branches (unit tests only); T05 partial; T06 not run. Gates G3 and G4 not met. Blocked: T05/T06 need approval (D-018). See PROGRESS.md "M05 state reconciliation". Original note: blocked by M03 and M04. The pure scene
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
- [ ] **T01 AmbientSceneEngine (pure).** Scene from viewport + regions + monitor geometry. Tests.
- [ ] **T02 Sink interface and null sink.** Tests that null sink = current behaviour.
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
