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
