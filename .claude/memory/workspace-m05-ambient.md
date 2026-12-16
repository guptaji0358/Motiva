# Workspace M05 (ambient rendering): state

Source of truth for milestone state: `new-feature/PROGRESS.md` ("M05 state reconciliation", 2026-12-15).
Verified 2026-12-15 by re-running unit tests in a scratch build (not live). Log: `new-feature/research/logs/m05-unit-reverify-2026-12-15.txt`.

## Where the code is (NOT on `main`)
- Unmerged branches only. Commits: T01 `708e205`, T02 `5908cac`, T03 `d6ef7f4`, T04 `3c02928` (branches `Claude/m05-t0N-*`).
- Live T05 notes: `ffe2c41`, `7eac793`, `765c506` on `Claude/m05-t05-live-regression-fb1d6f`.
- This worktree branch (`Claude/distracted-satoshi-048e5d`) has none of the M05 source files.

## Verified (unit tests, offscreen, Qt 6.12.1, scratch build)
- `WorkspaceAmbientTests` (T01): 9 passed.
- `WorkspaceAmbientSinkTests` (T02): 9 passed.
- `WorkspaceVisualCoordinatorTests` (T04): 16 passed.
- `WorkspaceAmbientOverlayTests` (T03 canvas/geometry, no D3D): 12 passed.
- Not re-run: full `Motiva` app build, other suites, `D3DWallpaperRenderer` hook.
- Note: `WorkspaceAmbientOverlayTests` needs `QT_GUI_LIB` defined; without it `QTEST_MAIN` builds a QCoreApplication and the font test aborts.
- T01 links M03/M04 sources (`MonitorViewportManager`, `SpatialRegionManager`), so it is not independent of them.

## Production wiring (2026-12-15, branch Claude/m05-wire-coordinator, unpushed)
- `WallpaperManager::rebuildWindows()` records each window's stable ID (`MONITORINFO` device name) and
  screen rect, then `wireAmbientLayer()` builds a `WorkspaceVisualCoordinator`, binds each window, and delivers
  `AmbientSceneEngine::buildScenes()`. Only under `MOTIVA_ENABLE_WORKSPACE`. Runtime gate: `workspace/ambientEnabled`
  (default off, `SettingsManager::workspaceAmbientEnabled()`). Teardown resets the coordinator before windows die.
- Placeholder inputs (decide later): workspace bounds 0,0,999,499 (copied from tests); regions are empty
  (no M04 region source in production); viewport records come from `sync()` only.
- Verified: Motiva builds ON and OFF (Qt 6.12.1, mingw 15.1.0). Suites offscreen: Ambient 9/9, AmbientSink 9/9,
  VisualCoordinator 16/16, AmbientOverlay 12/12. The glue itself has NO unit test (needs Win32).
- Not verified: live desktop with the flag on (NOT RUN, D-018 approval and D-019 open).

## Not verified / NOT RUN
- T05 live regression: steps 2-4 and 6 NOT RUN; step 5 (Explorer restart) NOT RUN (no attach). Baseline, restore and icon check PASS (24/24 icons unchanged).
- T06 hit-test check: not run.
- Overlay under video: hidden (D-019), user decision open.
- T04 has no production monitor-ID binding.

## Gates
- G3 (M03): closed by user 2026-12-15. Q-04 answered yes (D-012: shared icons, independent ambient). I4 partial (resolution and DPI PASS; unplug and primary NOT RUN).
- G4 (M04): closed on fallback by user 2026-12-15 ("free placement only"). Region I2 still NOT RUN.

## Rules
- Real-desktop tests need explicit user approval (D-018).
- Keep wallpaper changes additive and default-off.
- See [[decisions]] and [[known-issues]] for the wider rules.
