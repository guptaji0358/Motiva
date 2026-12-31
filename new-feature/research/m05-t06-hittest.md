# M05 T06 — hit-test check (ambient layer on vs. off): preparation

Date: 2026-12-16. Status: **preparation only. T06 NOT RUN.** Nothing was run on the real desktop. No file was edited except this one. Committed locally on the user's request; not pushed.

## What was read, and from where

- `.claude/memory/index.md` and root `CLAUDE.md` (read).
- The M05 milestone, the ambient code and the M05 notes exist **only on unmerged branches**, not in this worktree's HEAD (`11b6495`) or in `main`. Source was read with `git show` from **`Claude/m05-wire-coordinator`** (tip `adc7496`, 2026-12-15), the newest M05 branch. Other M05 branches (`Claude/m05-t01…t05`, `Claude/m05-t05-live-regression-fb1d6f`) are older or equal.
- Paths below are on `Claude/m05-wire-coordinator` unless marked otherwise.
- `new-feature/milestones/M05_AMBIENT_RENDERING.md` (T06 section), `.claude/memory/workspace-m05-ambient.md`, `new-feature/research/logs/m05-live-wire-2026-12-15.md`.

## Short answer

**The ambient layer cannot be turned on in the app as it runs today.** The M05 code is not in the current app source. On the M05 branch it can be turned on only in a special build plus a hand-written registry value, and then it draws almost nothing (an empty scene). Details and blockers below.

## Blockers (verified in source)

| # | Blocker | Evidence |
|---|---|---|
| B1 | **Code not in HEAD or main.** `Claude/m05-wire-coordinator` is not an ancestor of HEAD or `main`. This worktree has no `scripts/src/workspace/ambient/`. | `git merge-base --is-ancestor` → false for both. |
| B2 | **Compile flag is OFF by default** and no build script or preset turns it on. Without it the workspace/ambient code is not compiled. | `CMakeLists.txt:203` `option(MOTIVA_ENABLE_WORKSPACE … OFF)`; define at `CMakeLists.txt:227`. No `*.bat`/`*.json`/`*.cmake` hit for the flag on the branch. |
| B3 | **No UI switch.** The only gate is a QSettings key, read as `workspace/ambientEnabled`, default false. Settings dialog has no ambient entry. On Windows this is `HKCU\Software\Motiva\Motiva`, value `workspace/ambientEnabled` (the group is `workspace`). Setting it means writing the user's registry. | `SettingsManager.cpp:69-71` (ctor, org/app `"Motiva"`), `:161-162` (read, default `false`), `:165` (write); `SettingsManager.h:82-85`. Grep of `SettingsDialog` for "ambient": no hits. |
| B4 | **Read only when windows are built.** `wireAmbientLayer()` runs at the end of `rebuildWindows()` and checks the gate there, so the key must be set before the app starts. | `WallpaperManager.cpp:724` (rebuildWindows), `:789` (call), `:794` (def), `:804` (gate). |
| B5 | **Scene is empty by design.** Regions are never fed: the region manager is created empty and the comment says so. Viewport bounds are a placeholder. So no region outlines or labels are drawn. The only thing that can appear is a background fill. | `WallpaperManager.cpp:812-813` (comment: "regions are empty until the M04 region source is wired"), `:820` (new empty `SpatialRegionManager`). |
| B6 | **Overlay is hidden once any frame has been shown.** `setAmbientOverlay` presents only when `!m_videoFrameSeen`. `presentFrame` sets that flag for any frame that is not the overlay, and a still wallpaper also goes through `presentFrame`. So whether the overlay is ever seen depends on timing. Video wallpapers: never seen (decision D-019). | `D3DWallpaperRenderer.cpp:468` (check), `:495` (flag set), `:456-470` (setAmbientOverlay). |
| B7 | **Conflict with the 2026-12-15 live check.** That log says "no visible ambient overlay (expected: empty scene)", and it has no `[Ambient]` log line and no pixel check. The code says that when the overlay *is* presented, it paints an opaque dark fill (RGB 16,20,28) over the whole wallpaper, even with no regions. So "not observed" does not prove the overlay was off. A visual check is needed. | `AmbientOverlayCanvas.h:32` (`canvas.fill(QColor(16, 20, 28))`); `AmbientSceneEngine.cpp:32` (no record → empty) and `:35` (`hasViewport = true` when a record exists). |
| B8 | **Input path is not Motiva's.** Icon click, rubber-band selection, right-click menu and drag are handled by Windows Explorer's desktop icon list. Motiva has no code for them. The wallpaper window has no mouse handler, and its style is `WS_CHILD\|WS_VISIBLE` with `WS_EX_NOREDIRECTIONBITMAP` only (no transparency flags). So the ambient code changes pixels in that window and nothing about input. This makes equal hit-testing expected, but it is still an observation to record. | `WindowsDesktopWallpaper.cpp:398-399`; `D3DWallpaperRenderer.h:29` (comment on mouse/keyboard input); grep of wallpaper files for `WM_NCHITTEST`, `HTTRANSPARENT`, `WM_LBUTTON`, `WM_RBUTTON`, `WS_EX_TRANSPARENT`: no hits. |
| B9 | **Process gates are open.** D-018: any real-desktop run needs explicit user approval in chat. Milestone: G3 and G4 not met; T05 not complete (its step 5 needs an attach before Explorer restart, not reached); the user has not approved the default visual style (open question in M05). | `new-feature/milestones/M05_AMBIENT_RENDERING.md` (status, Prerequisites); `workspace-m05-ambient.md`; decisions D-018, D-019 in `DECISIONS.md`. |
| B10 | **Icon count baseline is unstable.** T05 recorded 24 icons; the 2026-12-15 log recorded 22. A fresh baseline is needed in the same session. | `workspace-m05-ambient.md` (T05); `m05-live-wire-2026-12-15.md`. |

**Bottom line:** T06 cannot give a meaningful "on vs. off" result today. The "on" state draws at most a background fill over the wallpaper, and that fill is hidden by a timing rule. The hit-test result is expected to be identical by construction (B8), so the manual run is confirmation, not discovery.

## Preconditions (all needed before any real-desktop step)

1. **User approval in chat** for each real-desktop step (D-018). This file is not approval.
2. A **scratch worktree on `Claude/m05-wire-coordinator`**, built with `MOTIVA_ENABLE_WORKSPACE=ON` (Qt 6.12.1 MinGW per the branch notes). Deploy to a scratch folder, not the folder the user normally runs. Do not commit.
3. **Back up** `HKCU\Software\Motiva\Motiva` before the run and **restore** it after. The key is the only switch.
4. **Still image wallpaper, no video set.** Setting a video changes the user's library (per T05 notes), so do not do it for this check.
5. **Stop the original app** before the run and **relaunch it** afterwards (the 2026-12-14 and 12-15 runs did this).
6. **Fresh read-only icon baseline** (positions and count) before each run, and the same snapshot method after each run.
7. **Same binary for both runs.** OFF = key absent or `false`. ON = key `true`, app restarted. (A flag-OFF build is a different binary, so it does not isolate the setting; optional.)

## Run order

1. Baseline snapshot (OFF). 2. Run the checklist (OFF). 3. Restore registry; restart original app; snapshot (should match baseline). 4. Set key `true`; restart the test build; snapshot (ON). 5. Run the checklist (ON). 6. Restore key; relaunch original app; final snapshot.

## PASS/FAIL checklist

Record each row as PASS or FAIL in both runs (OFF and ON), with a note. Use the same wallpaper and the same icons.

| ID | Check | OFF | ON |
|---|---|---|---|
| C0 | Test build starts, stays up 60 s, no crash, Explorer responsive | | |
| C1 | Overlay visible? (**record only, not pass/fail**: yes/no, what colour) | n/a | |
| C2 | Single click on an icon selects that icon; no icon moves | | |
| C3 | Rubber-band selection from empty desktop selects the same icons (same names and count) | | |
| C4 | Right-click on empty desktop shows the same menu items | | |
| C5 | Right-click on an icon shows the same menu items | | |
| C6 | Drag one icon to a new spot, release: it lands at the same place (within one grid cell); other icons unchanged | | |
| C7 | Icon positions and count after the run match the baseline snapshot (record count) | | |
| C8 | After restore: registry matches the backup; original app is running; icons match the baseline | | |

**Overall T06 PASS** only if C0, C2–C8 are PASS in both runs. C1 is evidence, not a gate: it tells whether the overlay was actually exercised. If C1 is "no" in the ON run, record that T06 tested no visible overlay; a PASS then covers only the setting being on, not the overlay being drawn.

**Overall T06 FAIL** if any row differs between OFF and ON. Record the exact row, the icon name, and the screenshot or snapshot.

## Not covered by this check

Video wallpaper (overlay is hidden by design, D-019), attach/detach, Explorer restart (T05 steps 2–5), DWM and GPU cost, and the visual style of the overlay (open user decision).

## Build status (2026-12-16)

- Scratch source: `git archive Claude/m05-wire-coordinator` (tip `adc7496`) into the session scratchpad, outside the repo.
- Configure: Qt 6.12.1 `mingw_64` at `C:/Qt`, MinGW 15.1 (`C:/Qt/Tools/mingw1510_64`), Ninja, `-DCMAKE_BUILD_TYPE=Release -DMOTIVA_ENABLE_WORKSPACE=ON`.
- Build: target `Motiva`, 90/90 steps, exit 0. Binary: `build/Motiva.exe` in the scratchpad (not deployed; no `windeployqt` run yet, so it cannot start outside the build folder).
- Deploy: `windeployqt --release` into the scratchpad `deploy/` folder (scratch copy, not the user's install). Exit 0.
- Registry backup: `HKCU\Software\Motiva\Motiva` exported to the scratchpad `motiva-settings-before.reg` (exit 0, 61 lines). Before-state: `workspace/enabled = true`; no `workspace/ambientEnabled` value.
- Stopped Motiva PID 17552 (`worktrees/zen-hamilton-e9da8d` build, m06-t01 soak session's app) on the user's explicit OK. The m06-t01 session was working at the time; it may need to restart its app.
- Icon baseline (read-only SysListView32 read, scratchpad `baseline-icons.json`): 22 icons, names and positions recorded.
- OFF run started: scratch `deploy\Motiva.exe` running (PID 12100), `workspace/ambientEnabled` absent. Launching the scratch app changes the desktop wallpaper.
- **Registry finding (not explained):** the first listing in this session showed `cloud`, `notifications` and `workspace` (with `workspace/enabled = true`) under `HKCU\Software\Motiva\Motiva`. The backup taken before the launch does not contain them, and it adds `explorer`, `intelligence`, `theme`, `themeEditor`. The change happened between those two reads, and I did not write to these keys. The backup therefore is not a full pre-session copy; the missing values can only be restored from the first listing (`workspace/enabled=true`; other values not captured). Cause unknown; the m06 sessions (soak, corruption) may write to this hive.
- Not done: OFF checklist (user at the screen), ON run, restore.
- **Computer-use limit (2026-12-16):** access granted to File Explorer at tier `click` (left-click only; no right-click, drag or typing) and to Motiva at `full`. C3–C6 need right-click or drag, so this session cannot run them. A screenshot showed the Motiva main window in front and a masked rectangle over the desktop, so the icons were not visible; C0/C2 were not run. The user must run the OFF checks by hand, or grant a tier that allows right-click and drag.
- **OFF run, partial (2026-12-16, after user OK to show desktop):** all open windows were minimised via the taskbar Show desktop corner (reversible: click it again). Desktop with wallpaper and icons visible; the scratch build's wallpaper is showing. C0: desktop responsive, no crash seen in a screenshot (only ~1 min observed). C2: single left-click on "Network" did not move it; the icon appears selected (subtle highlight, low-resolution check). C3–C6 not run (right-click and drag blocked by click-only tier). Icon positions not yet re-snapshotted.

## Next steps (for the user to decide)

- Approve or decline a real-desktop run. If yes, name the scratch build folder, and say whether the ON run should use a still image wallpaper only.
- Decide whether to merge `Claude/m05-wire-coordinator` into a branch that is tested (the milestone's G3/G4 gates are still not met).
- Ask for a visual check to settle B7 (does the dark fill appear on a still wallpaper with the setting on?) before recording T06 as a true "overlay on" result.

## Live run of 2026-12-31 (branch integrate/remaining-tasks, MSVC build, user approval in chat)

Still-image wallpaper, one monitor, `workspace/ambientTestRegions=100,100,300,200`.

| Check | Result |
|---|---|
| Gate on: overlay after "Set as background" | SEEN: opaque dark fill and the `test` region outline with label |
| Gate on: after one forced Explorer restart | SEEN again |
| Gate off: after "Set as background" | Normal wallpaper, no overlay |
| Icon positions (independent watcher, 26 icons) | Unchanged |
| Registry and installed app restored | `workspace` key removed; Run entry and browser host path as before |
| C2-C6 (click, rubber-band, right-click, drag), detach, video, Binary Rain | NOT RUN |

- With the gate on, the opaque fill hides the user's wallpaper completely. Decide before this feature is enabled.
- A fresh launch never attaches the wallpaper, so earlier "no overlay" results without a set-wallpaper action
  did not test the overlay.
