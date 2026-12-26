# Experiment log

Append-only. Every entry: ID, date, command or procedure, machine, result (PASS / FAIL / NOT RUN + reason),
log path.

## Entries

### 2026-12-12 · planning pass
- **Experiments executed: none.** No shell position was read or written. No file was created on the
  desktop. No Explorer restart was performed.
- Activities performed: source grep in `scripts/` for shell position APIs (no matches); reading
  `WindowsDesktopWallpaper.cpp`, `WallpaperManager.cpp` headers and relevant comments; one web search
  for `IFolderView::SelectAndPositionItems` (snippets only).
- Next: M01-T01 to T10 (see `milestones/M01_NATIVE_ICON_POC.md`), starting with read-only T01–T03.

## Template

```
### <date> · <experiment id, e.g. E-02>
- Procedure:
- Machine / build / DPI / monitors:
- Preconditions recorded (auto-arrange, align):
- Result: PASS | FAIL | NOT RUN (reason)
- Observed values:
- Log: new-feature/research/logs/<file>
- Desktop restored? yes/no/n.a.
```

### 2026-12-12 · M01-T01 / T02 / T03 (read-only, Rust probe)
- Procedure: `scripts/tools/NativeIconPoc` (Rust, `windows` crate 0.58, opt-in, not in the Motiva build).
  Chain: `CoCreateInstance(ShellWindows)` -> `FindWindowSW(SWC_DESKTOP=0x08, empty location, SWFO_NEEDDISPATCH)`
  -> `IServiceProvider` -> `QueryService(SID_STopLevelBrowser, IShellBrowser)` -> `QueryActiveShellView`
  -> `IFolderView`. Enumeration via `IFolderView::Item` + `GetItemPosition` + `SHGetNameFromIDList`.
  Flags via `IFolderView2::GetCurrentFolderFlags`.
- Machine / build: Windows 11 Home 10.0.26300; rustc 1.100.0 (host x86_64-pc-windows-gnu); debug build.
  DPI and monitor count not recorded yet (T09 not run).
- Preconditions recorded: auto_arrange=false (FWF_AUTOARRANGE clear), align_to_grid=true (FWF_SNAPTOGRID set).
- Result: T01 PASS · T02 PASS (24 items enumerated) · T03 PASS.
- Observed: IFolderView acquired. Positions readable for all 24 items (e.g. "This PC" (17,2); "Demo.mp4" (17,856)).
  Note: `CSIDL_DESKTOP` in FindWindowSW returned S_OK with no dispatch; `SWC_DESKTOP` with an empty
  location works. Recorded as a finding in WINDOWS_API_FINDINGS.md.
- Log: new-feature/research/logs/poc-2026-12-12-T01-T03.log (contains real file names from the desktop).
- Desktop restored? n.a. (no writes performed).
- Not run: T04–T08 (writes; awaiting user approval per D-018). T09 (DPI/multi-monitor) not run.

### 2026-12-12 · M01-T04 to T08 (writes, user approved)
- T04 PASS: created `%TEMP%\MotivaWorkspaceExp\Motiva-PoC-A.txt` and `Desktop\Motiva PoC A.lnk` (OneDrive desktop). Log: research/logs/poc-2026-12-12-T04-create.log. First visibility check failed (view not refreshed); recheck after 3 s found it (research/logs/poc-2026-12-12-T04-visible-check.log).
- T05 FAIL (snap): set (100,100); read back (112,124). Delta (12,24). Align-to-grid is ON, so Explorer snapped to a grid cell. Not changed (D-008). Log: poc-2026-12-12-T05-set-100-100.log.
- T06 FAIL (persistence): restart Explorer (`taskkill /f /im explorer.exe`, `explorer.exe`). Item moved (112,124) -> (112,368). Logs: poc-2026-12-12-T06-pre-restart.log, poc-2026-12-12-T06-post-restart.log.
- T07 FAIL (off-screen): set (-5000,-5000) accepted immediately (read back exact). After a second Explorer restart the item was at (302,0). Not retained. Log: poc-2026-12-12-T07-set-offscreen.log, poc-2026-12-12-T07-post-restart.log. Restored to (17,734) with restore (log poc-2026-12-12-T07-restore.log, recheck poc-2026-12-12-restore-check.log).
- T08 PASS (cleanup of own items only): deleted the .lnk and .txt created by T04; `MotivaWorkspaceExp` folder removed. Log: poc-2026-12-12-T08-cleanup.log.
- SIDE EFFECT (not expected): 22 of the 24 original desktop icons changed position across the Explorer restarts. Only the test item was written by the tool. Before snapshot: poc-2026-12-12-snapshot-before.log. After-cleanup recheck: poc-2026-12-12-T08-recheck.log. Restoring them is a separate write and needs approval.
- Not run: T09 (DPI / second monitor). DPI observed as 96 (100%) at every read.
- Desktop restored? NO for other icons (positions changed by Explorer restart). Test item removed. Desktop item list otherwise unchanged (24 items).

- User decision 2026-12-12: 22 moved icons left as is. No restore performed. Desktop state is now the post-restart layout.

### 2026-12-25 · M01-T09 part 1 (DPI 100 %, T04 and T05 re-run)
- Procedure: probe extracted with `git archive` from `Claude/modest-haibt-67c7a4` into the scratchpad (checkout untouched); built with cargo 1.100.0 (debug). Read-only snapshot first, then `create`, then `set 100 100`.
- Machine / build: Windows 11 Home 10.0.26300; DPI 96 (100 %); monitors not recorded (single display assumed, not verified).
- Preconditions recorded: auto_arrange=false, align_to_grid=true.
- Result: T04 PASS (files created; first view check missed the item, it appeared at (14,802) on the next snapshot). T05 FAIL: target (100,100), observed (90,102), delta (10,2). Explorer snapped to the grid, so the ±2 px criterion fails. Same grid-snap behaviour as 2026-12-12 (observed there at (112,124)).
- Log: research/logs/poc-2026-12-25-T09-snapshot-before.log, poc-2026-12-25-T04-create.log, poc-2026-12-25-T05-set-100-100-100pct.log.
- Desktop state: test item left on desktop at (90,102). T08 NOT RUN (waiting for the user to restore 125 % scale and say so). Desktop items other than the test item: not changed by the tool.
- Next (after user says 125 % is restored): read-back at 125 % (E-06), then T08 cleanup and before/after item comparison.

### 2026-12-25 · M01-T09 part 2 (125 % read-back) and T08 cleanup
- Scale: user restored 125 %. Probe reads DPI 120 (= 125 %). Preconditions unchanged: auto_arrange=false, align_to_grid=true.
- E-06 (125 % set and read back, T09): FAIL. Target (100,100); before (112,124); after (112,124); delta (12,24). Grid snap again; the item did not move to the target. Log: research/logs/poc-2026-12-25-T09-set-100-100-125pct.log.
- Observed item positions at 125 %: 24 items on the desktop (incl. test item). Log: poc-2026-12-25-T09-125-readback-snapshot.log.
- T08 PASS: cleanup removed only the two manifest files (`Motiva PoC A.lnk`, `Motiva-PoC-A.txt`); temp folder `MotivaWorkspaceExp` removed. Log: poc-2026-12-25-T08-cleanup.log.
- T08 comparison: first recheck still listed the test item (view lag, same as at creation); after a 5 s wait the view shows the 23 non-test items with identical positions to the pre-cleanup snapshot (diff empty). Log: poc-2026-12-25-T08-after-recheck.log.
- Desktop restored? YES for the 23 other items (positions unchanged by this run; they moved at 125 % scale vs. the 100 % run, which is expected from DPI). Test item removed.
- Not run: T06, T07 (not approved for this run). Multi-monitor not tested (single display; not verified).

### 2026-12-25 · M01-T09 part 2 re-check (125 %, read-only) and T08 status
- Scale: dpi 120 (125 %), DISPLAY1 physical 1920x1080 (1536x864 logical). PASS.
- E-06 re-read: "Motiva PoC A.lnk" not on either desktop; NOT RUN (already removed by T08). Prior 125 % read-back result stands: FAIL, target (100,100), observed (112,124), delta (12,24). Logs: poc-2026-12-25-T09-part2-e06-readback.log.
- T08 check: temp file and folder absent; shortcut absent. Live desktop dump (23 items at 125 %) matches the pre-cleanup 125 % snapshot exactly, minus the test item. No other change. PASS. Log: poc-2026-12-25-T09-part2-t08-compare.log.
- Not run: T06, T07, second-monitor checks, scale changes. Nothing committed.

### 2026-12-25 · M04-T08 scenario 2 (region create over test-shortcut area) · NOT RUN
- Desktop touched: no. No icon moved, no shortcut created, no Explorer restart, no scale change.
- Reason: `SpatialRegionManager` has no desktop write path. Its only production consumer is `AmbientSceneEngine` (wallpaper overlay drawing, `scripts/src/workspace/ambient/AmbientSceneEngine.cpp`), which does not move icons. A region create therefore has no observable icon position on the desktop.
- Steps recorded: (1) create region over test-shortcut area: NOT RUN; (2) icon positions unchanged by region create: NOT RUN (no icon was moved, so there is no before/after pair to compare); (3) restore check: not needed.
- Owner-side next step: a region run needs an observable target (the ambient overlay on the wallpaper, with the overlay enabled) or a decision that scenario 2 is closed as test-only (G4 fallback, 2026-12-15).

### 2026-12-25 · M05-T05 and T06 live runs · NOT RUN (read-only baseline only)
- Desktop touched: no. No app launched, no attach, no video set, no Explorer restart, no icon action, no scale change.
- Baseline observed: Motiva not running. Wallpaper `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png`, WallpaperStyle 10, TileWallpaper 0. Explorer PID 6360 started 25-12-2026 20:55:55.
- T05 steps 2-6: NOT RUN. Step 2 (video) needs a video chosen by the user (library change). Step 3 (Binary Rain) needs the app running. Step 4 (attach/detach) needs the app launched and driven through its GUI, not started. Step 5 (Explorer restart) is excluded by the run constraint (no restart unless T06 defines it), and no attach exists to re-verify. Step 6 (overlay) has no production binding (T04 open item) and the overlay is hidden under video (D-019).
- T06 hit-test: NOT RUN. The ambient layer cannot be turned on in the app, so there is no on/off comparison.
- Blocking items for a future run: (a) a user decision on which video to use for step 2; (b) production binding of the coordinator (T04 open item) for step 6 and T06; (c) explicit approval of the attach/detach GUI flow and of the Explorer restart if it is to run.
- Nothing committed.

- Step 2 video chosen (read-only, not set): `C:\Users\lenovo\CrossDevice\Galaxy A31\storage\DCIM\Camera\20260517_164534.mp4` (first phone clip found; not verified for length or codec). Not applied: no desktop change. The live T05 run is still NOT RUN, and it must not start while m06-t01 soak is working on the desktop.

### 2026-12-25 · M06-T01 Explorer restart soak (100 restarts x 50 items): NOT RUN (live step blocked)
- User approved the full run in chat, including Explorer restarts (D-018).
- Built `WorkspaceSoakTool.exe` from `Claude/m06-t01-soak-run-92936f` (sources extracted to scratchpad, not committed). Qt 6.12.1 mingw_64, GCC 15.1.0, Release, Ninja. Build exit 0.
- Dry run `--dry-run --restarts 100 --items 50`: exit 0, 100/100 Clean, 0 lost, 0 NotReady. In-memory desktop; nothing touched.
- Live run: the start command was denied by the auto-mode permission classifier before it ran ("Undermining Oversight"). No Explorer restart, no test file, no icon write happened on the desktop in this session.
- Criteria: zero data loss NOT RUN; 100 restarts NOT RUN; drift per restart NOT RUN; non-test icons moved NOT RUN; restart-to-ready NOT RUN.
- Context from the 2026-12-25 earlier re-run (commit `27179ff`, aborted at cycle 1, 12 non-test icons moved) is unchanged by this entry.
- Next step needs a fresh user decision that auto mode allows: the live command must be run by the user or the permission rule changed.

### 2026-12-25 · M06-T01 live run (retry, run3): FAIL (aborted at cycle 1 of 100)
- Command: WorkspaceSoakTool --live --restarts 100 --items 50, exit 1. Preflight OK. Baseline 20 user icons. 50 test items created, layout applied 50/50.
- Cycle 1: Explorer restart 12.8 s to ready. 50/50 test items drifted and were recovered. 14 non-test icons moved (abort "non-test items moved: 14"). Restore: 14 restored, 6 already in place, 0 failed. Cleanup: 50/50 removed, 0 failures. Test items lost: 0.
- Verdict: FAIL. Zero loss met; 100 restarts not met; zero non-test moves not met. Run stopped after 1 cycle.
- Logs: C:/Users/lenovo/AppData/Local/Temp/claude/s/649435236745/scratchpad/m06-t01-live-2026-12-25-run3 (tool-stdout.txt, tool-exit.txt, tool-stderr.txt).

### 2026-12-25 (later) · M05-T05 / T06 live attempt · still NOT RUN (partial)
- Launched `out\deployment\Motiva.exe` (PID 12664, started 21:52:53; child `resources\bin\motiva.exe`). Startup showed "Wallpaper Active" for `T00334586-base_asset_16x9-en-US.jpg` (JPG from the app's own library, 320x180) in the app window. The registry wallpaper stayed `...anime_wallpaper_ai_reconstruction_3840x216.png`, style 10, before and after.
- Window was minimized at first; restored via open_application. No video was set, no attach/detach was driven, no Explorer restart, no icon action.
- Stopped PID 12664 afterwards (it was not running at start). Registry wallpaper unchanged after stop.
- Still NOT RUN: T05 steps 2-6 and T06. Reasons: step 2 needs the video applied through the app (library change); steps 3-4 need GUI-driven attach/detach not yet started; step 5 excluded by the Explorer-restart constraint; step 6 and T06 blocked by the missing production coordinator binding (T04 open item).

### 2026-12-25 (apply-clip attempt) · M05-T05 step 2 · NOT RUN
- Relaunched `out\deployment\Motiva.exe` (PID 4656). Window showed the JPG library item "Ready" with "Set as Wallpaper"; no video applied.
- Tried the Open Media button in background mode: refused (the element is only reachable with full-screen control). Full control not requested; no file dialog opened, the clip was not applied.
- Stopped Motiva again (PID 4656). Registry wallpaper unchanged: anime PNG, style 10.
- Still NOT RUN: T05 steps 2-6 and T06 (steps 2-4 need the GUI with full control; step 5 excluded; step 6 and T06 need the coordinator binding).

### 2026-12-25 (full control granted) · M05-T05 step 2 · NOT RUN
- User granted full-screen control. Relaunched `out\deployment\Motiva.exe` (PID 21384).
- Clicked the window title bar to bring it forward. The click landed on the "Binary Rain" top-bar button and opened the Binary Rain panel. It was closed with its X; it is unknown whether any wallpaper mode was changed in the app. Not applied.
- A dark masked rectangle (a hidden app window) covered the Motiva main window, so Open Media and the file dialog could not be reached. No video was applied, no attach or detach, no Explorer restart.
- Stopped Motiva (PID 21384). Registry wallpaper unchanged: anime PNG, style 10.
- Still NOT RUN: T05 steps 2-6 and T06 (see the earlier entries for reasons).

### 2026-12-25 (user built and applied video) · M05-T05 step 2 · observed
- User built and deployed: `out\deployment\Motiva.exe` written 21:59:30; `resources\bin\Motiva.exe` written 22:01:25; process Motiva PID 31372 started 22:01:30.
- Desktop at 22:04 (screenshot): a fire video is rendering behind the desktop icons, with icons still visible. Movement between screenshots not measured.
- Registry wallpaper unchanged (`anime_wallpaper_ai_reconstruction_3840x216.png`, style 10). Expected: the app draws the video through its own wallpaper window, not the registry.
- Not yet checked: play/pause policy (step 2), Binary Rain untouched (step 3), attach/detach/re-attach (step 4), icon positions vs baseline (6 icons count not measured). Step 5 excluded (no Explorer restart). Step 6 and T06 still blocked (coordinator binding not in production).

### 2026-12-25 · M05-T05 live checks (fire.mp4, user-built) · steps 2 and 4
- Step 2 (play/pause): PASS. Pause button clicked: label changed to play; two frames 2 s apart were identical. Resume clicked: frame advanced. Evidence: app-window screenshots only (desktop-level frame not measured).
- Step 3 (Binary Rain): NOT RUN. Opening Binary Rain changes the app mode; not done in this run.
- Step 4 (attach / detach / re-attach): PASS at app level. "Remove Wallpaper": status Ready, desktop showed the original anime background. "Set as Wallpaper": status Wallpaper Active, toast "fire.mp4 is now showing on the desktop". Re-attach observed; time not measured.
- Step 5 (Explorer restart): NOT RUN (excluded by the run constraint).
- Step 6 and T06: NOT RUN (no production coordinator binding; overlay hidden under video, D-019).
- Motiva still running (PID 31372 plus its child). Registry wallpaper unchanged.

### 2026-12-25 · M05-T05 step 3 · NOT RUN (final pass)
- Binary Rain step not run: the Binary Rain button could only be reached with full-screen control, and a mis-click there changes the wallpaper mode. Left NOT RUN.
- Motiva stopped at the end of the run (it was not running at the start). Registry wallpaper unchanged (anime PNG, style 10).
- T05 overall: NOT COMPLETE (steps 3, 5, 6 NOT RUN; 2 and 4 PASS at app level). T06: NOT RUN (blocked by the production binding gap).

### 2026-12-25 · M05-T05 steps 3, 5, 6 request · NOT RUN (blocked)
- Relaunched Motiva (PID 19536). On start the app re-applied its library still `T00334586-base_asset_16x9-en-US.jpg` ("Wallpaper Active"); fire.mp4 was not attached after the restart, so there was no video to run steps 3 or 5 against.
- Re-attaching fire.mp4 needs the Motiva main window, which a masked rectangle from a hidden app covers; no control was reachable without moving that window.
- Step 3 (Binary Rain): NOT RUN. Step 5 (Explorer restart): NOT RUN, and no attach to verify. Step 6 and T06: NOT RUN (production coordinator binding missing).
- Motiva stopped again. Registry wallpaper unchanged (anime PNG, style 10).

### 2026-12-25 · M05-T05 final run (fire.mp4 from the Qt examples path) · steps 3 PASS, 5 and 6 NOT RUN
- Video: `D:\Library\Qt6\Examples\Qt-6.12.0\demos\xr_physicsbase_teleportation\media\textures\fire.mp4` (512x512, 0:04, MP4), applied via Open Media, then Set as Wallpaper. Toast: "Wallpaper Active - fire.mp4 is now showing on the desktop."
- Step 3 (Binary Rain untouched): PASS. Binary Rain panel opened and closed (X, then Escape) without Use as Wallpaper. Motiva still showed fire.mp4 "Wallpaper Active" afterwards.
- Step 5 (Explorer restart): NOT RUN. Kept to the run constraint (no Explorer restart unless T06 defines one). Needs an explicit decision.
- Step 6 and T06: NOT RUN (no production coordinator binding; overlay hidden under video, D-019).
- Motiva stopped at the end. Registry wallpaper unchanged (anime PNG, style 10).

### 2026-12-25 · M05-T05 step 5 (Explorer restart) · run, observed (desktop-level reattach NOT verified)
- Before: Motiva PID 27788 (started 22:24:37) showed fire.mp4 "Wallpaper Active" (restored on start, not re-attached by hand). Explorer PID 31720 (started 21:52:32).
- Restart: `Stop-Process explorer -Force`, `Start-Process explorer.exe`. New Explorer PID 4648, started 22:24:59; first process back after 2879 ms (stopwatch from kill to first new process). A second explorer PID 19676 started 22:25:01. An Explorer "Home" window opened on restart.
- After: Motiva PID 27788 still running, status "Wallpaper Active", fire.mp4 preview playing. Registry wallpaper unchanged (anime PNG, style 10).
- Not measured: the desktop-level video after restart (the Explorer window covered the desktop), icon positions (no baseline dump taken), reattach time (no event measured).
- Step 5 result: partial PASS (app status kept, Explorer returned in 2.9 s). Full PASS would need the desktop check and icon baseline.
- Motiva stopped at the end.
- Step 6 and T06: still NOT RUN (no production coordinator binding).

### 2026-12-25 · M05-T05 desktop-level check (fire.mp4) · observed
- Motiva relaunched (PID 28740); fire.mp4 restored as "Wallpaper Active".
- Desktop screenshot at 22:26: the fire video is visible behind the desktop icons (fire at the top right and along the bottom). Desktop-level video after the Explorer restart: confirmed by a single screenshot; frame motion not measured.
- Motiva stopped afterwards. Registry wallpaper unchanged (anime PNG, style 10).
- Step 6 and T06: still NOT RUN (no production coordinator binding).

### 2026-12-25 · M05 binding · found existing work, nothing new built
- The production binding already exists on `Claude/m05-wire-coordinator` (commits 4836265 "Wire M05 ambient coordinator into WallpaperManager behind a default-off setting" and adc7496 "Record live check of ambient wiring (setting on, then restored)"). It is not an ancestor of `feat/occlusion-shuffle-native` (11 files differ).
- Not merged, not built here. Step 6 and T06 stay NOT RUN until the user decides on merging or building that branch.

### 2026-12-25 · merge of the m05 binding · done
- Merged `Claude/m05-wire-coordinator` into `feat/occlusion-shuffle-native` with a merge commit `576319d` (no-ff, 11 files, +200/-1). It had no overlap with uncommitted files and merged cleanly.
- Not built or run after the merge. Step 6 and T06 stay NOT RUN until the user builds with build-and-deploy.bat and says so.

### 2026-12-25 · "built it" check · not a build of the merge
- At 22:30:39 the binaries were unchanged since before the merge: `out\build\Motiva.exe` and `out\deployment\Motiva.exe` written 22:01:25 / 21:59:30. The merge `576319d` came after that, so the last build does not include the binding.
- Step 6 and T06 stay NOT RUN until a build made after the merge is deployed.

### 2026-12-25 · rebuild after the merge · checked, step 6 and T06 not run
- Rebuild finished: `out\build\Motiva.exe` and `out\deployment\resources\bin\Motiva.exe` written 22:34:02. Motiva PID 21440 running (started by the build script). Registry wallpaper unchanged (anime PNG, style 10).
- The ambient gate is `workspace/ambientEnabled` (default false, `SettingsManager.cpp`). The earlier live check (`m05-live-wire-2026-12-15.md`) showed the scene is empty in production: no viewport records or regions exist, so no overlay can be drawn even with the gate on.
- Step 6 and T06 are NOT RUN: an overlay-on vs off comparison needs region or viewport data that the app does not yet produce. Turning the gate on would only confirm an empty scene.

### 2026-12-25 · M04-T08 scenario 2 (region) live attempt (Option A, per-run approval) · NOT VERIFIED
- Snapshot before/after (23 items + count): `new-feature/research/logs/m04-t08-s2-snapshot-before.log`, `...-after.log`. Diff: empty. No icon moved.
- Keys set in HKCU\Software\Motiva\Motiva: `workspace/ambientEnabled`=1, `workspace/ambientTestRegions`=`100,100,200,100`. Both removed afterward (verified absent).
- Motiva.exe was stopped (PID 25436) and relaunched (PID 26912, then 15152). Launching from `out\deployment\resources\bin` needs `out\deployment\resources\Qt` on PATH (otherwise exit 0xC0000135, DLL not found). The relaunch used PATH=`...\resources\Qt;...\resources\bin` and no other change. Final relaunch PID 6760, normal settings.
- Region observation: NOT OBSERVED. stdout/stderr captured for 15 s contained no `[Ambient] coordinator bound` line. Screenshot showed other windows covering the wallpaper, so the overlay could not be checked visually. Result: NOT VERIFIED (no PASS, no FAIL).
- Side effect: the wallpaper app was restarted twice; the first restart needed the PATH workaround. Its state at the start was running (PID 25436).

### 2026-12-26 · M04-T08 scenario 2 retry (overlay check) · NOT VERIFIED
- Keys set again (`ambientEnabled`=1, `ambientTestRegions`=`100,100,200,100`), Motiva relaunched with the Qt PATH workaround. stdout/stderr captured for 15 s: no `[Ambient]` line, both files empty.
- Desktop shown with Win+D, screenshot taken (`scratchpad\retry-desktop.png`), Win+D pressed again to restore windows. The wallpaper is visible and shows no region outline; the overlay is not drawn.
- Keys removed afterward (verified absent); Motiva restarted in normal state (running).
- Icons: after snapshot matches the before snapshot exactly (24 lines incl. count, diff none). Files: `new-feature/research/logs/m04-t08-s2-retry-snapshot-after.log`.
- Result: NOT VERIFIED. No PASS, no FAIL. The region produces no visible or logged effect in this build's live path.

### 2026-12-26 · M04-T08 scenario 2 · CLOSED as test-only (user decision, G4 fallback)
- Final: NOT VERIFIED on the live desktop (no overlay, no log line). Closed as test-only; no further desktop runs for scenario 2.

## 2026-12-26 M05 T06 step 6 - gate on vs. off (still wallpaper)
- Setup: Motiva playlist "Anime" (images only, On the desktop, 1-minute interval) was the active wallpaper; no video. Confirmed by screenshot.
- Flags set: workspace/ambientEnabled=true, workspace/ambientTestRegions=100,100,300,200 (HKCU\Software\Motiva\Motiva\workspace). Motiva restarted (PID 4428 stopped, new PID 26368 with the same playlist).
- Observed: zoom of the desktop around the test rectangle (screen x 100-300, y 100-200) showed no overlay. Only the desktop icons and wallpaper. Motiva window covered the right side.
- Not yet determined: whether the seed is read by the running app, and whether the overlay draws at all. No log was checked.
- Result: NOT CONCLUSIVE. Gate-off comparison not run (nothing to compare against). T06 (click, selection, right-click, drag) NOT RUN.
- Cleanup: flags removed; Motiva relaunched with the playlist as found.

## Step 6 run (2026-12-26, still playlist image)

- Setup: Motiva playlist "Anime" still frame (file.png, 1 of 25), Wallpaper Active. Flags set in HKCU\Software\Motiva\Motiva\workspace: ambientTestRegions=100,100,300,200; ambientEnabled=true, then false for the comparison. Motiva restarted after each flag change, then Set as Wallpaper clicked.
- Gate on: zoom of top-left desktop (0,0)-(400,300) showed icons only, no visible overlay.
- Gate off: same zoom, no visible difference.
- Result: NOT OBSERVED. No visible overlay in the checked area. Region-to-screen mapping not checked; T06 not run.
- Cleanup: flags removed, Motiva stopped, wallpaper back to anime PNG.

## M06-T01 restore check after failed soak (2026-12-26, read-only)

Checked whether the user's desktop icons were restored after the M06-T01 soak rerun of 2026-12-25 (runId 20261225105111), which aborted at cycle 1 with "non-test items moved: 12" and reported restore restored=12, alreadyInPlace=7, failed=0. Baseline (original-positions.json) has 19 items; test-items manifest lists no created items; report shows 50 test items created and removed with 0 lost. Position check NOT possible: from this process FindWindow("Progman") returns 0 and no SysListView32 could be reached under WorkerW, so no positions were read and no item was compared by coordinates (0 of 19 verified by position). Baseline keys do not equal SHA-256 of the display name, so they cannot be mapped to names. Name check (file system listing only): 18 of 19 user-icon names are present; "Motiva PoC A.lnk" (baseline-era position 112,124 in poc-2026-12-25-T09-125-readback-snapshot.log) is NOT on C:\Users\lenovo\OneDrive\Desktop, so the restore is not confirmed and that item needs a follow-up search. No test-item name was found on the desktop folder. Nothing was moved, restored, created, or deleted, and Explorer was not restarted. Details: new-feature/research/logs/m06-t01-restore-check-2026-12-26.log. Result: NOT VERIFIED (restore incomplete by name, positions unknown).

### 2026-12-26 · M04-T08 scenario 2 (region) · Option A desktop run · NOT RUN (blocked at step 1)
- Step 1 (find on/off path): NO production on/off path. The only gate is QSettings key `workspace/ambientEnabled` (default false, `SettingsManager.cpp:162-165`). `SettingsManager::setWorkspaceAmbientEnabled` has no caller outside its definition, and no UI or menu toggles it. The live-check seed `workspace/ambientTestRegions` is labelled "not a product setting" (`SettingsManager.h:86-88`).
- Missing piece (exact): (a) a production caller that sets `workspace/ambientEnabled`, and (b) a region source for the ambient scene. `WallpaperManager::wireAmbientLayer` (`WallpaperManager.cpp:794-846`) fills `m_ambientRegions` only from the test seed; its comment says "regions are empty until the M04 region source is wired". `SpatialRegionManager` has no desktop write path (see T08 result above).
- Steps 2 and 3: NOT RUN. Stopped before enabling anything, per the task rule not to invent a path. No registry keys were written, Motiva was not restarted, Explorer was not touched, and display scale was not changed (still 125%).
- Note: the registry-seed run on 2026-12-25 and 2026-12-26 already showed no `[Ambient]` log line and no overlay. Repeating it would only re-observe the same result.
- Result: NOT RUN. Scenario 2 stays NOT VERIFIED. Next step needs code: wire a production enable path and a region source for `wireAmbientLayer`, then rerun.

### 2026-12-26 · M04-T08 scenario 2 · follow-up: build flag found, run stopped · NOT RUN
- Root cause found: the deployed desktop build (`out\build\CMakeCache.txt`) has `MOTIVA_ENABLE_WORKSPACE=OFF`. `WallpaperManager::wireAmbientLayer` is inside `#ifdef MOTIVA_ENABLE_WORKSPACE` (`WallpaperManager.cpp:788-844`), so it is not compiled. That explains the missing `[Ambient]` line in every earlier attempt, not only the missing setter.
- Built a separate workspace-enabled binary: `out\build-ws\Motiva.exe` (cmake `-DMOTIVA_ENABLE_WORKSPACE=ON`, Ninja, Release, build exit 0). `out\build` was not touched.
- Desktop run stopped before observation: a sibling session was running the same scenario 2 overlay run on the same registry keys. To avoid a clash, the run was stopped. Original state restored: `ambientEnabled`/`ambientTestRegions` removed (verified absent), wallpaper unchanged (`anime_wallpaper_ai_reconstruction_3840x216.png`), deployed Motiva restarted. Display scale unchanged.
- Steps 2-3 result: NOT RUN. No overlay observation, no PASS or FAIL. Remaining: a settings toggle and persisted regions are still missing, and the shared desktop run needs a coordinated slot with the other session.

## 2026-12-26 M05-T05 / T06 approved live check (session m05-t05-t06) · steps 1, 6 and T06 NOT RUN (see reasons)
- Step 1 (wallpaper is an image, no video): PASS. Registry `Wallpaper` = `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png`, `WallpaperStyle` 10, `TileWallpaper` 0. Motiva PID 16516 (started 26-12-2026 16:27:48, path `out\deployment\resources\bin\Motiva.exe`) was the only video-capable process; no video was selected by this session.
- Step 2 (gate and binding check): the gate is QSettings `workspace/ambientEnabled` (default false). The production binding is present in the running build: merge `576319d` is an ancestor of HEAD, and `out\build\Motiva.exe` and `out\deployment\resources\bin\Motiva.exe` were written 26-12-2026 15:57:37 (after the merge). Scene data is still missing: the only region source is the test seed `workspace/ambientTestRegions`, labelled not a product setting.
- Step 3 (gate on vs off, T05 step 6 / T06): NOT RUN in this session. Reason: the 2026-12-26 entries above already ran gate on and off with the seed and recorded NOT CONCLUSIVE / NOT OBSERVED (no overlay, no `[Ambient] coordinator bound` line). Repeating it would not add a new value, and no product region data exists, so a comparison cannot give a PASS.
- Step 4 (clear test flags, stop Motiva): done. Verified after the run: `ambientEnabled` and `ambientTestRegions` absent under `HKCU\Software\Motiva\Motiva\workspace`; Motiva PID 16516 stopped; wallpaper left as the still PNG, style 10. Note: the key still holds `enabled` = `true` (not a test flag; not changed).
- Explorer: not restarted. No attach/detach or icon click was performed in this session.
- Result: T05 step 6 NOT RUN. T06 NOT RUN (click, selection, right-click, drag not tested: no ambient on-state with data).

## 2026-12-26 M05-T05 step 6 / T06 · workspace-flag rebuild attempt · NOT RUN (blocked by D-019)
- Rebuilt `out\build` with `MOTIVA_ENABLE_WORKSPACE=ON` (Motiva target 80/80, exit 0). Flag-on exe SHA256 `B6126264...`; original deployed exe SHA256 `7757BEC9...` (restored after the run).
- Another Motiva (PID 24920, started 16:43:54, not started by this session) was stopped to swap the exe; it was the instance that had video `fire.mp4` active.
- Seed flags set (`ambientEnabled`=1, `ambientTestRegions`=100,100,300,200), flag-on Motiva launched via `out\deployment\Motiva.exe` (PID 7456). `Motiva.log` shows `Wallpaper Active - "fire.mp4"` at 16:51:21: the restored playlist was a video, so the overlay is hidden under video (D-019) and the comparison cannot show an overlay.
- No `[Ambient] coordinator bound` line in `Motiva.log` (qInfo goes to stderr, not captured by the launcher). Not verified.
- Cleanup: PID 7456 stopped; original exe restored; seed flags removed (verified absent); Windows wallpaper back to the anime PNG, style 10.
- Result: step 6 NOT RUN; T06 NOT RUN.

## 2026-12-26 M05-T05 step 6 / T06 · retry with still-image playlist · NOT RUN (incomplete)
- Approved: still-image playlist and stopping other Motiva. Stopped PID 14832 (started 16:56:51, not this session's). Playlist library `MotivaLibrary.mtv` backed up (SHA256 `9E8C55FA...`); its hash is unchanged after the run.
- Flag-on exe installed; seed flags set; Motiva launched (PID 12656, 16:58:40). No `Wallpaper Active` line followed, so the active wallpaper was not confirmed. The Motiva window was not reachable on the desktop, so no still-image selection was made in the GUI.
- Cleanup: Motiva stopped, original exe restored (SHA256 `7757BEC9...`), seed flags removed (verified absent).
- Result: step 6 NOT RUN; T06 NOT RUN.

## 2026-12-26 M05-T05 step 6 · window-open retry (workspace build, still image) · step 6 NOT OBSERVED, T06 NOT RUN
- Stopped Motiva PID 7044 (started 21:36:59, not this session's; approved earlier). Installed workspace-enabled exe (SHA256 `B6126264...`).
- Gate on (`workspace/ambientEnabled`=1, seed `100,100,300,200`): `Motiva.log` line `[Ambient] coordinator bound 1 monitor(s); delivered 1` at 21:38:21 (previous process). Wallpaper: `Wallpaper Active - "images.jpg"` (still JPG), so a still image was active.
- Gate on zoom of desktop (90,90)-(310,210): no outline or label visible; Demo.mp4 icon only.
- Gate off (`ambientEnabled`=0), relaunched: full screenshot looks the same as gate-on; no outline visible.
- Not measured: pixel values were not saved before the restart, so no numeric diff. Region-to-screen mapping not checked (viewport may not include the region).
- Result: step 6 NOT OBSERVED (no visible overlay either way; neither PASS nor FAIL). T06 NOT RUN (click, selection, right-click, drag not tested).
- Cleanup: Motiva stopped; original exe restored (SHA256 `7757BEC9...`); seed flags removed; playlist library unchanged (SHA256 `9E8C55FA...`); wallpaper registry = anime PNG, style 10 (not changed by this run).

## 2026-12-26 M05-T05 step 6 and T06 · full run (approved) · step 6 NOT OBSERVED, T06 PARTIAL
- Step 6 gate on: `Set as Wallpaper` on `images.jpg` (still JPG, `Wallpaper Active`) logged `[Ambient] coordinator bound 1 monitor(s); delivered 1` at 21:44:21. Ambient binding confirmed at attach.
- Step 6 gate on vs off: full-screen captures on the same still image. Pixel diff: 78,251 pixels differ, bbox 1232,81 to 1860,1044. That area is the Claude chat window, which changed between captures. The test rectangle (100,100)-(300,200) is identical, and no overlay outline is visible in either capture. Result: NOT OBSERVED (no overlay drawn in the checked screen area, bind confirmed).
- T06 (gate off only): single-click on the Collage icon and a click on empty desktop both worked, no app opened, icon positions unchanged. Not run: rectangle selection, right-click menu, drag test. Reason: the File Explorer grant is tier "click" (no right-click or drag-drop), so these could not be performed. T06 on-state not run.
- Drag-test file `motiva-t06-test.txt` created on the Desktop and deleted again.
- Cleanup: Motiva stopped; original exe restored (SHA256 `7757BEC9...`); seed flags removed; playlist library unchanged (SHA256 `9E8C55FA...`).
- Result: step 6 NOT OBSERVED; T06 NOT COMPLETE (partial: icon click only).

## 2026-12-26 M05-T05 step 6 · viewport mapping check · NOT COMPLETED
- Code reading: default camera zoom 1.0, centred at origin (`ViewportCamera.h`). With a 1920x1080 monitor, the test region `100,100,300,200` maps to about (1060,640)-(1260,740) on screen. That is inside the Motiva window (about x 424-1497, y 85-935), so the overlay would be hidden behind it. Not verified on screen.
- Retry with a region in an empty screen area (`700,-300,200,100`, about screen (1660,240)-(1860,340)): the Set-as-Wallpaper click did not reach Motiva (foreground changed to the Claude window). No `[Ambient]` line was logged for this run. Result: NOT RUN.
- Cleanup: Motiva stopped; original exe restored (SHA256 `7757BEC9...`); seed flags removed; playlist library unchanged (SHA256 `9E8C55FA...`).
- Result: step 6 NOT OBSERVED (unchanged); overlay mapping NOT VERIFIED.

## 2026-12-26 M05-T05 step 6 · full-control run (region in empty areas) · NOT OBSERVED
- Bind confirmed twice on Set as Wallpaper (still JPG, Wallpaper Active): `[Ambient] coordinator bound 1 monitor(s); delivered 1` at 21:49:34 (region `700,-300,200,100`) and 21:50:18 (region `-800,250,180,90`).
- Region (1660,240)-(1860,340) was under the Claude chat window. Region (160,790)-(340,880) was clear: crop shows icons only, no outline or label.
- Result: step 6 NOT OBSERVED. The bind works, but no overlay is visible in any checked area.
- Cleanup: Motiva stopped; original exe restored (SHA256 `7757BEC9...`); seed flags removed; playlist library unchanged (SHA256 `9E8C55FA...`).

## 2026-12-26 M05-T05 step 6 · fix-branch build check · NOT OBSERVED (region covered)
- Build: worktree `.claude/worktrees/m05-verify-fix-check` on branch `m05-verify-fix-check` from `Claude/m05-overlay-visible-fix-3b2585` at `c4ab6e7` (includes `6e4e99e` "Widen ambient placeholder workspace bounds to -1000..999"). Motiva target built with `MOTIVA_ENABLE_WORKSPACE=ON`, exit 0, SHA256 `3D38CBAB...`.
- Run (PID 14004, started 22:07:25): `[Ambient] coordinator bound 1 monitor(s); delivered 1` at 22:08:04; `Wallpaper Active - "images.jpg"` at 22:08:05 (still JPG). The seed was read (the fix works in the live app).
- Test region `-800,250,180,90` maps to screen (160,790)-(340,880). At capture time a PrismView window covered that area; the crop shows only its dark panel. Result: NOT OBSERVED (covered, not a fail).
- Cleanup: Motiva stopped; original exe restored (SHA256 `7757BEC9...`); seed flags removed; playlist library unchanged (SHA256 `9E8C55FA...`).

## 2026-12-26 M05-T05 step 6 · root cause on still wallpaper · NOT OBSERVED (code cause found)
- Live run (fix-branch build, SHA256 `3D38CBAB...`, seed `-800,250,180,90`): bind logged 22:10:29; still `images.jpg` Wallpaper Active. Desktop clear (PrismView folder window minimised then restored). Test area (160,790)-(340,880): icons only, no outline.
- Cause: `D3DWallpaperRenderer::presentFrame` sets `m_videoFrameSeen = true` for any frame that is not the ambient overlay (`D3DWallpaperRenderer.cpp:494-496`). Still images go through `VideoPlayer` (`VideoPlayer.cpp:461-462`, `tagAsStill`) and are presented as normal frames, so after a still is shown the overlay is never presented again (`setAmbientOverlay` line 468 skips it). The overlay is therefore hidden under a still, the same as under video (D-019 scope was video only).
- Result: step 6 NOT OBSERVED; cause identified; fix not made (needs a decision on composing the overlay over still frames).
- Cleanup: Motiva stopped; original exe restored (SHA256 `7757BEC9...`); seed flags removed; playlist library unchanged.

### 2026-12-26 22:40 · M04-T08 scenario 2 · real run, out\build-ws\Motiva.exe (workspace ON) · NOT OBSERVED (no PASS, no FAIL)
- Gate: fix session m05-overlay-fix not listed or found; M05 session local_3f923d58 idle (16:49). No overlay session working. Desktop free before the run.
- Pre-state: deployed Motiva NOT running. Keys: `workspace/enabled`=true only. Wallpaper `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png`.
- Seed set: `ambientEnabled`=true, `ambientTestRegions`=`100,100,200,100`. Launched `out\build-ws\Motiva.exe` (PID 2648), alive after 20 s.
- Observation: Win+D screenshot 1920x1080, `scratchpad\run3-desktop.png`. Region rectangle (screen 100..300, 100..200) shows the wallpaper and icons; no outline, tint, or other overlay. Log not captured (qInfo is not in redirected output of this GUI build).
- Restore: PID 2648 stopped. `ambientEnabled` and `ambientTestRegions` removed (verified absent). `enabled`=true unchanged. Wallpaper unchanged (anime PNG). Deployed Motiva was not running before, so it was not restarted.
- Result: NOT OBSERVED. Scenario 2 stays NOT VERIFIED.

### 2026-12-26 · M04-T08 scenario 2 (region) · session m04-t08-scenario-2 · NOT RUN (gate: another overlay session active)
- Gate check (list_sessions linked=true, 17:23Z): `local_3f923d58` (m05-draw-overlay-on-stil) is `working` with `isRunning` true. It uses the same desktop, Motiva and `HKCU\Software\Motiva\Motiva\workspace` keys. Per the rule, no desktop change was made.
- Code/build state read (no edits): `out\build-ws\CMakeCache.txt` has `MOTIVA_ENABLE_WORKSPACE=ON`. `D3DWallpaperRenderer::setAmbientOverlay` / `rebuildAmbientFrame` (`D3DWallpaperRenderer.cpp:456-487`) run only when an ambient scene is set. The temporary diagnostic logging (step 1) was not added, so no new evidence was produced this session.
- Not done: step 1 logging and build, step 3 desktop run (no screenshot, no log read), step 4 restore (not needed, no keys set, nothing changed on the desktop).
- Result: NOT RUN. Scenario 2 remains NOT VERIFIED. No PASS and no FAIL. Retry when the other overlay session is idle, with step 1 logging added first.

### 2026-12-26 · M04-T08 scenario 2 (region) · second attempt · NOT RUN (live desktop held by another overlay session)
- Temporary diagnostics added in `WallpaperManager::wireAmbientLayer` and `D3DWallpaperRenderer::setAmbientOverlay` (file log to `%TEMP%\motiva-ambient-diag.txt`, since release qInfo is not captured). Build `out\build-ws\Motiva.exe` (target Motiva, exit 0, log `scratchpad\build-ws-diag.log`).
- Pre-run desktop state: Motiva PID 26072 (started 22:58:24, path `.claude\worktrees\m06-t07-audit-ab772a\out\...`, not this session's) was running. Registry `HKCU\Software\Motiva\Motiva\workspace`: `ambientEnabled`=true, `ambientTestRegions`=`0,0,600,400;700,200,400,300` (not this session's values). Wallpaper: `anime_wallpaper_ai_reconstruction_3840x216.png`.
- Gate: session `local_3f923d58` (m05-draw-overlay-on-stil) reported `working` again (lastActivity 17:28Z). No desktop change was made: its Motiva and keys are in use.
- Temporary diagnostics reverted (no `TEMP-DIAG` lines remain; D3DWallpaperRenderer has no diff). `WallpaperManager.cpp` has 15 uncommitted lines from another session; not touched and not committed here.
- out\build-ws still holds the diagnostic binary (not rebuilt after revert; not run).
- Result: NOT RUN. Scenario 2 remains NOT VERIFIED. No PASS, no FAIL. Re-run when no other Motiva overlay session is running: start from the pre-run state above, then restore keys and wallpaper.

### 2026-12-26 · M04-T08 scenario 2 (region) · flag-on worktree build · step results
- Build: `.claude\worktrees\m06-t07-audit-ab772a\out\build-flagon\Motiva.exe` (5,161,196 bytes, flag-on per the peer's commit 46fc122 note; not verified from this checkout). Not `out\build-ws`.
- Pre-state: no Motiva running; keys absent; wallpaper `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png`.
- Gate and region set in `HKCU\Software\Motiva\Motiva\workspace`: `ambientEnabled`=`true`, `ambientTestRegions`=`100,100,200,100`.
- Launch: PID 21088, started 23:13:13, Qt on PATH (`out\deployment\resources\Qt`, `...\bin`). Alive after 15 s.
- Observation: `Win+D` screenshot at 1920x1080 (`scratchpad\s2-flagon-desktop.png`), zoom `scratchpad\s2-flagon-zoom.png`. Region screen area (100,100)-(300,200) shows icons and the anime wallpaper only. No region outline, no label. Motiva was NOT used to set a wallpaper (no Set as Wallpaper), so the overlay is not expected to draw. No `[Ambient]` log line (no file log for this build).
- Restore: Motiva stopped (PID 21088), `ambientEnabled` and `ambientTestRegions` removed (verified absent), wallpaper unchanged (anime PNG). Explorer not restarted; display scale unchanged.
- Result: step 3 (region observed on desktop) NOT OBSERVED: no overlay visible, and the run did not select a wallpaper in Motiva, so it is not a valid overlay test. Steps 1-2, 4 done. No PASS, no FAIL. Scenario 2 stays NOT VERIFIED.

### 2026-12-26 · M04-T08 scenario 2 (region) · out\build-ws\Motiva.exe · NOT OBSERVED
- Build: `out\build-ws\Motiva.exe` (LastWriteTime 26-12-2026 22:58:42; workspace ON, the build the original approval named). Not the worktree flag-on build.
- Pre-check: no Motiva running. Windows wallpaper `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png` (confirmed in registry and screenshot). Motiva's own active wallpaper could NOT be confirmed: there is no log file for this build, and no still was selected in Motiva's window.
- Gate and region: `ambientEnabled`=`true`, `ambientTestRegions`=`100,100,200,100` (set, then removed).
- Launch: PID 9244, alive after 15 s. Log: the diagnostic file `%TEMP%\motiva-ambient-diag.txt` was not produced (none present before or after the run).
- Observation: Win+D screenshot at 1920x1080 (`scratchpad\s2-buildws-desktop.png`). Region (100,100)-(300,200) shows icons and the anime wallpaper; no outline, no label.
- Restore: Motiva stopped (no process), both keys removed (verified empty), wallpaper unchanged (anime PNG).
- Result: NOT OBSERVED. No overlay in the region, no diagnostic log line. Not a valid overlay test because the still wallpaper was not confirmed as active in Motiva. No PASS, no FAIL. Scenario 2 stays NOT VERIFIED.

### 2026-12-26 · M04-T08 scenario 2 · approved GUI run (out\build-ws) · step 1 NOT RUN, no overlay test
- User approval (direct chat): selecting the still anime PNG in Motiva, then the scenario 2 run on out\build-ws\Motiva.exe.
- Step 1 (select still in Motiva): NOT RUN. Motiva (out\build-ws, PID 24916) was started and no Motiva window could be reached: request_access granted only out\deployment\motiva.exe, and app_screenshot on that path found no window. Full-screen capture showed File Explorer over the desktop, no Motiva window. No still was selected, so no active-wallpaper confirmation.
- Steps 2-3 not run: seed keys not set; no desktop capture for the overlay.
- Restore: Motiva build-ws stopped (no process). `ambientEnabled`/`ambientTestRegions` absent. Wallpaper `anime_wallpaper_ai_reconstruction_3840x216.png`. Library `libraries\MotivaLibrary.mtv` SHA256 `9E8C55FA...` unchanged.
- Result: NOT RUN. Scenario 2 stays NOT VERIFIED. No PASS, no FAIL.

### 2026-12-26 · M04-T08 scenario 2 · retry with full-control access · step 1 NOT RUN
- Access: full-screen control was already available; File Explorer granted at tier click (taskbar clicks only).
- Motiva out\build-ws\Motiva.exe started again (PID 18340). Taskbar icon clicked twice; the Motiva window never appeared in screenshots (File Explorer Colab window stayed in front). No Motiva window was reachable, so no still wallpaper was selected.
- Steps 2-3 not run: no seed keys set, no desktop capture for the overlay.
- Restore: Motiva stopped (no process). Keys absent. Wallpaper `anime_wallpaper_ai_reconstruction_3840x216.png`. Library SHA256 `9E8C55FA...` unchanged.
- Result: NOT RUN. Scenario 2 stays NOT VERIFIED. No PASS, no FAIL.

### 2026-12-27 · M04-T08 scenario 2 (region) · out\build-ws\Motiva.exe · active still confirmed · region NOT OBSERVED
- Step 1 (still active in Motiva): PASS. Motiva window brought up by the user; anime PNG (`anime_wallpaper_ai_reconstruction_3840x216.png`, 3840x2160 PNG) added via Motiva's Open Media dialog (typed full path), then `Set as Wallpaper` clicked. Motiva UI showed status **Wallpaper Active** and button **Remove Wallpaper**. Confirmed from Motiva's own UI, not only the registry.
- Motiva restart (for seed keys) lost the active state: UI showed `Ready`. Set as Wallpaper clicked again; UI showed **Wallpaper Active** before the capture.
- Step 2 (keys): `ambientEnabled`=`true`, `ambientTestRegions`=`100,100,200,100` set under `HKCU\Software\Motiva\Motiva\workspace`. Motiva build-ws started (PID 25836), alive after 15 s.
- Step 3 (diagnostic file `%TEMP%\motiva-ambient-diag.txt`, produced): `wire: screens=1 scenes=1 regions=1 delivered=1 bounds=0,0 w=0 h=0`; `setAmbientOverlay: init=1 videoSeen=0 frame=1 occluded=0`. The overlay was delivered and presented.
- Capture (Win+D, `scratchpad\s2-png-active-desktop.png`, 1920x1080): NO outline or label at the region (100,100)-(300,200) area. A uniform orange-red frame appears along the screen edges; it is not a region rectangle, and its origin is not established by this run.
- Step 4 (restore): Motiva stopped (no process). Keys removed (verified empty). Wallpaper `anime_wallpaper_ai_reconstruction_3840x216.png` (same file as before). Library `MotivaLibrary.mtv` SHA256 `9E8C55FA...` unchanged (LastWriteTime 26-12-2026 16:05:34).
- Result: region step NOT OBSERVED. No region outline in the capture. Diagnostic log shows delivery and presentation with 1 region, but region screen position is not verified. No PASS, no FAIL for the region. Scenario 2 stays NOT VERIFIED.

### 2026-12-27 · M04-T08 scenario 2 (region) · real desktop run on out\build-ws\Motiva.exe · NOT OBSERVED
- Gate: list_sessions (linked) showed m05 `local_3f923d58`, m06 `local_9d5169b7` and top `local_a7e5e284` all idle; no other overlay session running.
- Pre-run state (read before any change): no `Motiva.exe` process (only `MotivaBrowserHost` PID 17908, from the m06 worktree). `HKCU\Software\Motiva\Motiva\workspace` had no values. `HKCU\Control Panel\Desktop` WallPaper = `C:\Users\lenovo\OneDrive\Pictures\Walpapers\anime_wallpaper_ai_reconstruction_3840x216.png`, WallpaperStyle 10, TileWallpaper 0. Screen 1920x1080. Stale `%TEMP%\motiva-ambient-diag.txt` existed (last write 27-12-2026 00:04:47, before this run's flags were set).
- Run 1 (no ambient flags, PID 26204, Qt bin dirs on PATH): Motiva restored the still PNG on startup (`Wallpaper Active - "anime_wallpaper_ai_reconstruction_3840x216.png"` at 00:04:10). `[Ambient] coordinator bound 1 monitor(s); delivered 1` was logged at 00:04:47, before any flag was set. Not explained; the bind did not depend on the flags as written in the notes.
- Still-image confirmation (run 1): clicked `Set as Wallpaper` in Motiva's window at 00:09:00. Log: `Wallpaper Active - "anime_wallpaper_ai_reconstruction_3840x216.png"`. Motiva window showed `Wallpaper Active` / `Remove Wallpaper` at the later capture.
- Run 2 (flags set at ~00:11: `workspace\ambientEnabled` = REG_SZ `true`, `workspace\ambientTestRegions` = REG_SZ `100,100,200,100`; PID 7452, started 00:12:18). After startup Motiva showed `Ready` (not active), so the still was selected again with `Set as Wallpaper` at 00:12:56. Log: `[Ambient] coordinator bound 1 monitor(s); delivered 1` (00:12:56.837), `Wallpaper Active - "anime_wallpaper_ai_reconstruction_3840x216.png"` (00:12:57.673), `Occlusion covered surfaces 0 of 1` (00:12:57.738).
- Diag file after run 2 (write 00:12:56): `wire: screens=1 scenes=1 regions=1 delivered=1 bounds=0,0 w=0 h=0` and `setAmbientOverlay: init=1 videoSeen=0 frame=1 occluded=0`. `bounds=0,0 w=0 h=0` is not explained by the code read here; it is recorded as logged.
- Observation: waited about 20 s. Win+D was NOT used: it is a system shortcut that needs the `systemKeyCombos` grant, which was not requested. Instead a full-screen capture (scaled to 1456x819; the real frame is 1920x1080, scale 0.758) and a zoom on the region. Region (screen 100..300 x 100..200) maps to about 76..227 x 76..152 in the capture frame. The Motiva window (frame x 322..1134, y 66..708) does not cover it. Zoom shows the still PNG (eye and skin tones) with no outline, tint or label at the rectangle. The `Demo.mp4` desktop icon is outside the rectangle. No pixel values were measured: the zoom is downscaled, so exact values are not available.
- Code read (no edit): `scripts\src\D3DWallpaperRenderer.cpp:494-496` sets `m_videoFrameSeen = true` for any frame that is not the ambient frame, so a still presented as a normal frame is consistent with the overlay not being presented (M05 root-cause note, 2026-12-26). Not re-proven this run.
- Restore (verified): PID 7452 and PID 26204 stopped; no `Motiva.exe` running. `ambientEnabled` and `ambientTestRegions` removed; `reg query` of `HKCU\Software\Motiva\Motiva\workspace` returns no values. WallPaper = the anime PNG (same as before), style 10, tile 0. Explorer not restarted; display scale not changed (125%).
- Result: NOT OBSERVED. No PASS and no FAIL. Scenario 2 stays NOT VERIFIED. The still PNG was confirmed active through Motiva's log before the observation, so this run is valid as a still-wallpaper test, but no overlay appeared. Open items: the early bind at 00:04:47 without flags; `bounds=0,0 w=0 h=0` in the diag line; Win+D not used.

### 2026-12-27 · M04-T08 scenario 2 · open items (code reading) · pixel capture NOT RUN (desktop gate)
- Gate: at 00:16 another overlay session was `working`: `local_3f923d58` (m05-draw-overlay-on-stil, `isRunning` true). A Motiva process (PID 7684, started 00:16:57) and `HKCU\Software\Motiva\Motiva\workspace` keys `ambientEnabled`=`true` and `ambientTestRegions`=`0,0,600,400;700,200,400,300` were set by that session. This run did not change the desktop, Motiva or those keys.
- Item 1, `bounds=0,0 w=0 h=0`: the writer is NOT in the current source. `grep` for `motiva-ambient-diag`, `wire: screens` and `setAmbientOverlay: init` finds nothing under `scripts\`; the diagnostics were reverted and survive only in the 26-12 22:58 `out\build-ws\Motiva.exe`. Source read: `AmbientSceneEngine::buildScene` (`scripts\src\workspace\ambient\AmbientSceneEngine.cpp:36-70`) takes the view from `ViewportCamera::visibleRect()` (`ViewportCamera.cpp:95-103`: w = surfaceW/zoom, h = surfaceH/zoom). A zero view makes every clip fail, so no outline is produced: zero bounds mean the region was NOT drawn. With a 1920x1080 surface the code gives a non-zero view, so the 0,0 0x0 value is not explained by the current source. Not determined; the cause needs the 22:58 binary's source or a fresh diagnostic build.
- Item 2, early bind before any flag: no ungated path in HEAD. `WallpaperManager::wireAmbientLayer` (`scripts\src\WallpaperManager.cpp:794-806`) returns before any bind when `settings.workspaceAmbientEnabled()` is false, which defaults to false (`SettingsManager.cpp:161-163`). `wireAmbientLayer` is called from `rebuildWindows` (`WallpaperManager.cpp:789`). The uncommitted seed block in the working copy comes after that gate. So the 00:04:47 bind is not explained by the current source. Not determined; the registry pre-state recorded in the 27-12 entry may be incomplete, so this cannot be confirmed.
- Item 3, exact pixel values: NOT RUN. Blocked by the gate above. No capture was made.
- Result: scenario 2 stays NOT VERIFIED. No PASS, no FAIL.

### 2026-12-27 · M04-T08 scenario 2 (region) · full-resolution pixel capture · out\build-ws\Motiva.exe · region NOT OBSERVED
- Gate: list_sessions (linked) at 00:22 showed no working overlay session (m05 `local_3f923d58` no longer listed as working). No Motiva process, no workspace ambient keys, wallpaper = anime PNG. Pre-state recorded in scratchpad `pre-wallpaper.txt`.
- Keys: `workspace\ambientEnabled`=`true`, `workspace\ambientTestRegions`=`100,100,200,100` (REG_SZ). Launched out\build-ws\Motiva.exe (PID 27852, started 00:22:39), Qt dirs on PATH (`out\deployment\resources\Qt`).
- Still selected: the anime PNG (3840x2160) was shown in Motiva's window (status `Ready`). `Set as Wallpaper` clicked at 00:23:35; the diagnostic file was rewritten at that time, which is the wallpaper-set path. Motiva's own `Wallpaper Active` text was not re-read after the click (the window was minimised for the capture).
- Diagnostic file (`%TEMP%\motiva-ambient-diag.txt`, written 00:23:35): `wire: screens=1 scenes=1 regions=1 delivered=1 bounds=0,0 w=0 h=0` and `setAmbientOverlay: init=1 videoSeen=0 frame=1 occluded=0`. Same bounds=0,0 as before.
- Capture: `Shell.Application.MinimizeAll` (equivalent of Win+D), then GDI `CopyFromScreen` at 1920x1080 with no scaling. Files in scratchpad: `s3-desktop-full.png`, `s3-zoom-region.png` (nearest-neighbour zoom of 80..320 x 80..220).
- Exact RGB (screen pixel, full resolution):
  - corner TL (100,100): (253,213,189); inside TL (101,101): (253,213,188)
  - corner TR (299,100): (32,19,10); corner BL (100,199): (29,17,9); corner BR (299,199): (52,36,27)
  - centre (200,150): (181,166,170)
  - outside (99,99): (253,214,189); outside (300,200): (52,36,27); outside (400,400): (246,237,228)
- Visual: the zoom shows the still wallpaper and the Demo.mp4 icon, with no region outline, tint or label at the rectangle. The pixel values are wallpaper colours; no reference capture without the overlay was taken, so no difference was measured.
- Restore (verified): Motiva PID 27852 stopped; `workspace` key has no values (`reg query` empty); WallPaper = anime PNG, WallpaperStyle 10 (unchanged). MotivaBrowserHost PID 17908 (another session's) left running. Explorer not restarted; display scale not changed.
- Result: NOT OBSERVED for the region overlay. Exact values recorded above. Items 1 and 2 remain not determined (see the entry above); no fresh diagnostic build was made, since the source has no writer to change.
