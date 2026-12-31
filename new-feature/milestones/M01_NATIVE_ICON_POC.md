# M01 — Native icon positioning proof-of-concept

**Status:** done (2026-12-12). Gate G1 closed: bounded-workspace fallback (D-011).
**Deviations recorded:** T05 snapped to grid (FAIL vs ±2 px); T06, T07 FAIL (positions not kept across Explorer restart; off-screen not kept); acceptance "no other item changed" NOT met (22 of 24 icons moved across restarts; user chose to leave them, 2026-12-12). **T09 outstanding** (DPI / second monitor; NOT RUN; needs a multi-monitor test environment). Probe is Rust, non-production, under `scripts/tools/NativeIconPoc/`.

## Objective
Prove, on the dev machine, that Motiva can (a) acquire the desktop folder view, (b) enumerate desktop
items with stable keys, (c) read and set positions with supported interfaces, and (d) keep positions
across an Explorer restart. Answer Q-01, Q-02, Q-03 as far as one machine allows.

## Scope
- Read-only enumeration and position reads (always allowed with the user present).
- Writes only to test shortcuts that the experiment itself creates in `%TEMP%\MotivaWorkspaceExp\`
  and then places on the desktop — **requires user approval before the first write (D-018)**.
- A throwaway console tool. Not linked into `Motiva.exe`.

## Out of scope
- Any UI, any settings, any integration with wallpaper code, any change to existing source files.
- Off-screen placement beyond the single E-04 check.

## Prerequisites
- Qt 6.12.0 / MinGW 13.1 toolchain available (see `.claude/memory/development-workflow.md`).
- User present, desktop interactive, approval for E-02/E-03/E-04 writes recorded in `PROGRESS.md`.
- Auto-arrange and align-to-grid states recorded before testing.

## Expected source files (new; none existing modified)
- `scripts/tools/NativeIconPoc/main.cpp` (console app, Win32 + COM)
- `scripts/tools/NativeIconPoc/NativeIconPoc.pro` or CMake target `NativeIconPoc` (opt-in, not in the
  default build)
- `new-feature/research/EXPERIMENT_LOG.md` (results)

## Exact tasks
- [ ] **T01 Acquire desktop view.** `CoCreateInstance(CLSID_ShellWindows)` → locate the desktop window →
  `IServiceProvider` → `IShellBrowser` → `IShellView` → `IFolderView`. Print `ItemCount`. (Read-only.)
- [ ] **T02 Enumerate.** Use `IFolderView::Items` (or `IShellFolder::EnumObjects` on the desktop folder)
  to list items; print parsing name, display name, type, and `GetItemPosition`. (Read-only.)
- [ ] **T03 Preconditions.** Read auto-arrange and align-to-grid state (via `IFolderView::GetCurrentFolderFlags`
  with `FWF_AUTOARRANGE`, `FWF_SNAPTOGRID`). Record. (Read-only.)
- [ ] **T04 Create test item.** With approval, create `Motiva-PoC-A.lnk` in `%TEMP%\MotivaWorkspaceExp\`
  and a desktop shortcut to it named `Motiva PoC A`. Record its key.
- [ ] **T05 Set and verify (E-02).** Call `SelectAndPositionItems` with `SVSI_POSITIONITEM` to
  (100,100), then read back. Record observed vs target, and the DPI scale.
- [ ] **T06 Persistence across restart (E-03).** Note position; restart Explorer
  (`taskkill /f /im explorer.exe` then `explorer.exe`) with approval; read back. Record.
- [ ] **T07 Off-screen (E-04).** With approval, set a position outside the visible rectangle (e.g. x = −5000).
  Read back immediately, then after Explorer restart. Record whether retained. **Restore the item to a
  visible position afterwards.**
- [ ] **T08 Cleanup.** Remove only the test shortcut and folder created by T04. Verify nothing else changed
  (compare item list before/after).
- [ ] **T09 Multi-monitor and DPI (E-05, E-06)** if a second monitor or a scale other than 100 % exists. **Partly run 2026-12-25:** DPI 100 % and 125 % read-backs FAIL; multi-monitor NOT RUN. Left unchecked.
  Otherwise record `NOT RUN`.
- [ ] **T10 Write findings** into `research/WINDOWS_API_FINDINGS.md`, `research/EXPERIMENT_LOG.md`,
  `research/COMPATIBILITY_MATRIX.md`, and update `TECHNICAL_RESEARCH.md` `[A]` → `[V]` only where observed.

## Expected results (hypotheses, NOT evidence)
- H1: T01–T02 succeed on Windows 11 build 26300.
- H2: T05 succeeds with observed within ±2 px.
- H3: T06 retains position.
- H4: T07 off-screen is clamped or dropped (this is the main uncertainty).

## Acceptance criteria
- T01, T02, T05 pass with logged output, or a documented reason they cannot.
- Each E-xx has a recorded result: PASS / FAIL / NOT RUN with reason.
- No item on the desktop other than the test item changed (T08 comparison logged).

## Test cases
See tasks. Each produces a log file named `poc-<date>-<task>.log` under `new-feature/research/logs/`
(create only when running).

## Technical risks
- R-01, R-02, R-11 (see RISKS). An Explorer restart during T06/T07 can briefly hide the desktop.
- Test shortcut may be left behind if the tool crashes → the tool must write its created-item list
  first and clean up on next run.

## Definition of done
- Gate G1 decision written in `PROGRESS.md` (proceed / re-scope), with the user's answer to Q-05 if G1 fails.
- All E-01…E-06 results recorded (PASS/FAIL/NOT RUN).
- No changes to existing `scripts/src` or `scripts/include` files.

## Recovery / rollback
- Tool keeps a manifest of items it created and positions it changed (original positions read first).
  `--restore` reverts positions and deletes created items.
- If the desktop looks wrong: restart Explorer; the Recycle Bin contains only shortcuts the tool created
  (and they are deleted on cleanup, not sent to the bin).

## Component dependencies
None (standalone tool).

## Dependencies on subsequent milestones
M02 depends on G1. If G1 fails on off-screen placement, M02 uses the bounded-workspace model (D-011).

## Run log: 2026-12-25 (T09 in progress)
- T04 PASS (test shortcut created; view check needed a second snapshot).
- T05 at 100 % (DPI 96): FAIL. Target (100,100), observed (90,102), delta (10,2). Grid snap (align-to-grid on).
- T09 (DPI 125 % read-back, E-06): NOT RUN yet. Waiting for the user to restore 125 %.
- T08 cleanup: NOT RUN yet (after the 125 % read-back).
- Details: new-feature/research/EXPERIMENT_LOG.md (2026-12-25 entry).

## Run update: 2026-12-25 (T09 and T08 done)
- T09 DPI 100 %: T05 FAIL (observed (90,102) for target (100,100)).
- T09 DPI 125 % (120 DPI): read-back FAIL (observed (112,124) for target (100,100); delta (12,24)). Grid snap.
- T08 cleanup: PASS. Test shortcut and temp file removed; 23 other items unchanged in the before/after comparison.
- Multi-monitor (E-05): not tested (single display, not verified).
- Details: new-feature/research/EXPERIMENT_LOG.md (2026-12-25 entries).

## Run update: 2026-12-25 (T09 part 2 re-check)
- Scale 125 % confirmed (dpi 120, 1536x864 logical). PASS.
- E-06 re-read: test shortcut already absent (removed by T08); prior 125 % read-back FAIL (observed (112,124) for target (100,100), delta (12,24)) stands. NOT RUN for a new read.
- T08 re-check: temp file/folder absent, shortcut absent; 23 other desktop items identical to the pre-cleanup 125 % snapshot. PASS.
- Logs: research/logs/poc-2026-12-25-T09-part2-e06-readback.log, poc-2026-12-25-T09-part2-t08-compare.log.
