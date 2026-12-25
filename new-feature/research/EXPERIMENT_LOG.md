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
