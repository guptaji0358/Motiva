# M06-T01 Explorer restart soak: harness and status

Date: 2026-12-16. Branch `Claude/m06-t01-soak-07d20b` (worktree `zen-hamilton-e9da8d`), not committed.

**Status: Phase 1 done (harness, unit tests, dry-run). Phase 2 RUN 2026-12-16 with explicit user approval in
chat (D-018): 100/100 real Explorer restarts, 50-item layout, zero data loss, but written positions did NOT
survive any restart (50/50 drift every cycle; recovered by re-apply every cycle). See "Phase 2 results".**

## Base commit (read first)

The worktree was created at `11b6495`, which has no workspace code (`new-feature/`, `scripts/src/workspace/`).
The branch was fast-forwarded to `adc7496` (`Claude/m05-wire-coordinator`, on top of
`feat/occlusion-shuffle-native`), the newest commit with M01-M05. Whoever merges this work must merge it on
that line, not on `main`.

## What was built

| File | Role |
|---|---|
| `scripts/tests/soak/ExplorerRestartSoak.h/.cpp` | Pure soak engine (no Win32). Uses `IShellPort` + `NativeIconPositionController` for all reads/writes. |
| `scripts/tests/soak/SoakFakes.h` | In-memory desktop (fake port + fake environment) with failure injection. Used by dry-run and tests. |
| `scripts/tests/soak/NativeSoakEnvironment.h/.cpp` | Real desktop: test files, Explorer restart, stop file, manifest. Live mode only. |
| `scripts/tests/soak/WorkspaceSoakTool.cpp` | CLI: `--dry-run` (default), `--live`, `--restore-only`. |
| `scripts/tests/WorkspaceSoakTests.cpp` | 17 test cases on the fake desktop. |
| `scripts/tests/CMakeLists.txt` | Two targets appended (`WorkspaceSoakTests`, `WorkspaceSoakTool`); nothing else changed. |

No app code was changed. The app's `workspace/enabled` flag is not read or written; the harness passes
`featureEnabled=true` only to its own controller calls. Feature stays default-off.

### Run sequence (engine)

1. **Preflight** (nothing created or written if it fails): shell ready; auto-arrange off (D-008, never
   changed); enough free cells for the layout (100 px grid from the right edge, skipping cells within 50 px of
   any existing icon, inside the visible desktop).
2. **Baseline snapshot** of every existing icon = original positions (PERSISTENCE §6). In live mode the tool
   writes it to `<run-dir>/original-positions.json` *before* anything changes.
3. **Test layout**: create 50 test items, wait until the shell lists them, write the layout through
   `NativeIconPositionController` (verify by read-back). Reference = verified position (or grid cell if
   Explorer snapped it). Setup aborts unless all 50 verify.
4. **100 cycles**: restart Explorer, invalidate COM handles, wait for ready (30 s budget, 500 ms poll), settle
   3 s, compare test items with the reference (±2 px) and other icons with the baseline. On drift: one recovery
   (re-apply only the drifted items, verified). 5 s between cycles (R-16).
5. **Abort conditions** (checked every cycle): stop file `<run-dir>/STOP`; shell not ready 3 cycles in a row;
   restart failing 3 in a row; any test item missing while the shell answers (loss); any non-test icon moved
   (`maxNonTestItemsMoved = 0`); recovery failing 3 cycles in a row.
6. **Always, also after an abort**: "disable and restore": write original positions back for icons that moved,
   report icons no longer present, delete nothing of the user's; then remove only this run's test items.
   Test item loss is counted from the final ready snapshot.

### Safety rails in live mode

- Refuses unless all three are given: `--run-dir`, `--approval "<text>"`, env `MOTIVA_SOAK_LIVE=I_HAVE_APPROVAL`.
  `--dry-run` together with a live mode is refused. The guard runs before COM/shell is touched.
- Test items: empty files `Desktop\MotivaSoak-<runId>-NN.txt`. Creation refuses an existing name (`NewOnly`).
  Manifest `<run-dir>/test-items-manifest.json` is rewritten after every file.
- Removal deletes a file only if it is in this run's manifest, has the run prefix, is in the Desktop folder and
  is still 0 bytes. Otherwise it is left and reported.
- Positions are written only for baseline icons (restore) and this run's test items. Unit test
  `neverWritesUnknownKeys` checks this.
- Crash recovery: `--restore-only --run-dir <dir>` writes `original-positions.json` back and removes the files
  in the manifest (same rules).

## What ran (Phase 1) — all on the in-memory desktop

Build: Qt 6.12.1 / MinGW 15.1 (`mingw1510_64`), Release, standalone `scripts/tests` project, both targets, no
warnings. Logs: `research/logs/m06-t01-soak-dryrun-2026-12-16.txt`.

`WorkspaceSoakTests`: **19 passed, 0 failed, 0 skipped** (17 cases + init/cleanup), offscreen. Cases: clean
100x50; drift recovered; drift with grid snap; one not-ready cycle; not ready 3x -> abort with zero loss;
restart failures -> abort; lost test item -> abort, reported, 49 removed; foreign icon moved -> abort and
restored; recovery failing 3x -> abort; stop file; auto-arrange preflight (no create, no write, no restart);
too few cells; partial create still cleaned; look-alike user item never deleted; layout visible/avoids icons/
deterministic; no writes to unknown keys; report JSON.

`WorkspaceSoakTool --dry-run` scenarios (exit 0 = completed with zero loss):

| Injection | Result |
|---|---|
| none | 100/100 clean, 50 placed, 0 lost, 10/10 originals in place, 50 removed. exit 0 |
| drift@3, drift@40, notready@17, grid | 97 clean, 2 recovered, 1 not ready, 0 lost. exit 0 |
| notready@5,6,7 | abort "shell not ready 3 times in a row" after 7 cycles; 0 lost; restore OK; 50 removed. exit 1 |
| foreign@12 | abort "non-test items moved: 1"; restore put it back (restored 1, in place 9). exit 1 |
| lose@30 | abort "test item lost: 1"; zeroDataLoss false; 49 removed, 1 reported not found. exit 1 |
| stop@21 | abort "stop file present" after 20 cycles; restore + cleanup ran. exit 1 |
| autoarrange | preflight abort; 0 created, 0 writes, 0 restarts. exit 1 |
| `--live` / `--restore-only` without env guard; `--live --dry-run` | refused, exit 2, run dir not created |

The dry-run found and fixed two report bugs before this record: a not-ready cycle counted all test items as
lost, and a real loss was reported as "not ready".

## Phase 2 results (live, real desktop)

Approval: user, in chat, 2026-12-16 ("Approve live run" for: short check 3x5, then 100x50). Build as in
Phase 1. Artifacts: `research/logs/m06-t01-live-short-2026-12-16/`, `research/logs/m06-t01-live-full-2026-12-16/`
(report.json with all 100 cycles, manifest, approval text). `original-positions.json` kept in the scratch run
dir only (hashed keys + positions of the user's icons).

**Test conditions:** Windows 11 build 26100.10248 (Explorer.EXE 10.0.26100.10248), `AutoRestartShell=1`, Desktop
folder `C:\Users\lenovo\OneDrive\Desktop` (OneDrive-synced), 19 user icons, auto-arrange off. A scratch
`Motiva.exe` (PID 12100, another session's `m05-wire\deploy` build) ran from 20:39:28 for the whole of both live
runs (reported by the parent session; not started or stopped here). A sibling `WorkspaceScaleBench.exe` ran
around 20:38-20:39. A File Explorer window ("Downloads", separate process, 21:12) was opened during the full run
(not by the harness).

| Run | Time | Result |
|---|---|---|
| Short attempt 1 | ~20:38:54 | Refused, exit 2, nothing created. Explorer had crashed on its own at 20:38:45 (`comctl32.dll`, 0xc0000005; cause unknown, before the tool started) and was restarting at 20:38:57, so the baseline snapshot got NotReady. Correct refusal. |
| Short 3 restarts x 5 items | 20:39:48, 59 s | exit 0. 3/3 Recovered (5/5 drift each), 0 lost, 19/19 user icons in place, 5/5 files removed. |
| **Full 100 x 50** | 20:41:01-21:16:56 (2155 s) | **exit 0. 100/100 cycles Recovered, 0 Clean, 0 NotReady, 0 RestartFailed, 0 aborts. Test items lost: 0. Recovery write failures: 0. User icons moved by restarts: 0 in all 100 cycles. Restore: 19/19 already in place, 0 failed, 0 gone. Cleanup: 50/50 removed, 0 failures; 0 `MotivaSoak-*` files left on the Desktop.** |

Restart-to-ready time (restart request until all 50 test items listed): min 11.9 s, median 12.0 s, p90 16.7 s,
max 24.4 s (cycle 34); 8 cycles above 20 s (17-20, 34, 37, 58, 69). All within the 30 s budget.

### Findings

1. **Positions written with `SelectAndPositionItems` are not kept across a forced Explorer restart.** Every
   cycle all 50 test items came back off the layout (each cycle wrote them again before the next restart, so
   this holds even ~20 s after the write). The 19 user icons, whose positions Explorer had saved before the
   run, never moved. Likely cause (unverified): Explorer saves desktop positions only on a clean exit or on
   its own schedule, and `TerminateProcess` skips that. This answers E-03 for the kill case: after a crash,
   `GetItemPosition` returns Explorer's own default placement, not the written position.
2. **Recovery works**: re-applying the layout after ready verified 5000/5000 writes (100 x 50), so the
   reconcile-after-`TaskbarCreated` design (PERSISTENCE section 3) is required, not optional; R-01's mitigation
   holds. With the default "report, do not write" policy, a user would see the layout lost after every
   Explorer crash.
3. Zero data loss: no test item lost, no user icon moved, no file left. Acceptance "zero data loss in T01" met.
4. Not measured: a clean Explorer exit (Task Manager "Restart", sign-out) - the case where Explorer may save
   positions. Which restart path ran (AutoRestartShell or the harness's `CreateProcess` fallback) was not
   logged; the final shell's parent had already exited, so it could not be told after the run.

## What did NOT run

- Clean-exit restart variant (see finding 4) and sleep/resume (M06 scope, not T01).
- The product "disable and restore" path does not exist; the harness's restore (PERSISTENCE section 6
  semantics) ran after both live runs and found all 19 icons already in place, so its write path was exercised
  live only for test items (layout/recovery), not for user icons (exercised in unit tests and dry-run).
- Other suites (R1 regression) were not re-run: no shared code changed.
- Memory files (`.claude/memory/`) not updated: shared with parallel sessions; see "Status text" below.

## Known limits of the harness

- "Disable and restore" is implemented in the harness (PERSISTENCE §6 semantics). The app has no
  enable/disable flow that records `original-positions.json`; that product path is untested because it does
  not exist yet.
- Live mode kills `explorer.exe` 100 times: open File Explorer windows close and the taskbar blinks each time.
  If Motiva is running, its wallpaper reattach is exercised as a side effect but not measured here.
- If the Desktop folder is synced (OneDrive backup), the 50 test files sync too.
- Wall time for 100 cycles was 36 min (5 s spacing + ~12 s restart + 3 s settle).

## How to re-run Phase 2 (needs approval per run, D-018)

From a Developer PowerShell with the build folder on PATH (`C:\Qt\6.12.1\mingw_64\bin`):

```powershell
$env:MOTIVA_SOAK_LIVE = 'I_HAVE_APPROVAL'
.\WorkspaceSoakTool.exe --live --run-dir <dir> --approval "<who, date>" --restarts 100 --items 50
```

Abort any time: create `<dir>\STOP`. After a crash: `--restore-only --run-dir <dir> --approval "..."`.
A short `--restarts 3 --items 5` live run first is recommended.

## Status text for PROGRESS.md / M06 (not edited here)

> M06-T01 DONE 2026-12-16 (user-approved live run): 100/100 Explorer restarts with a 50-item test layout,
> zero data loss (0 items lost, 0 user icons moved, 50/50 test files removed). Finding: written icon positions
> are lost on every forced Explorer restart (50/50 drift, 100/100 cycles); re-apply after ready recovered all
> 5000 writes. Restart-to-ready median 12.0 s, max 24.4 s. Clean-exit restart not tested. Harness:
> `scripts/tests/soak/`, `WorkspaceSoakTests` 19/0/0. Report: `research/m06-t01-soak.md`.

## Run of 2026-12-31 (MSVC build, user approval in chat)

Tool: `run_watched.ps1` with the independent `desktop_watcher.py` (26 own icons; the tool tracks 23).

| Stage | Result |
|---|---|
| 1 restart x 1 item | exit 0, watcher diff 0 moved |
| 3 restarts x 5 items | exit 0, watcher diff 0 moved |
| 100 restarts x 50 items | aborted after cycle 1: "non-test items moved: 1". 50/50 test drift, 0 test items lost, 50 removed |

- The tool reported restore OK (1 restored, 22 in place), but 10 s later the watcher still saw that icon one grid row
  lower. The watcher's `restore` put it back (26 icons, 0 moved). Why the tool's restore did not hold is not known.
- `NativeDesktopPort` skips items without a file-system path, so the tool neither watches nor restores them.
- Why the icon moved is not known.


## Fix and passing run, 2026-12-31 (later the same day)

Harness changes (uncommitted when written): user icons restored after the test files are deleted, verified by a
later read with retries (a grid snap no longer counts); baseline checked after setup; layout uses Explorer's
icon spacing (95x122 here); tool is DPI aware; virtual icons tracked by shell parsing name (soak tool only);
refusals for untracked or unreadable icons, a reused run folder, or a monitor left of/above the primary; a pass
needs every restart recovered and nothing missing. Offline: `WorkspaceSoakTests` 24/0, `WorkspaceIdentityTests`
27/0 (MSVC, `out/task023`). Which change stopped the earlier icon movement is not isolated.

| Stage | Result |
|---|---|
| 1x1 first try | refused before any change: desktop could not be read; did not repeat, cause unknown |
| 1x1, 3x5 | passed; 27/27 icons in place |
| 100x50 | passed: 100/100 Recovered, 0 lost, 27/27 in place, 50 removed; restart-to-ready median 12.1 s, max 12.9 s; watcher diff 0 moved |

Finding stands: all 50 test positions drift on every forced restart (snap-to-grid on). TASK-023 words this as
"without position drift"; it was marked passed (drift recovered) on the user's delegation, "your choice matters".
Not tested: icon positions after a normal sign-out and sign-in. Logs: `logs/m06-t01-live-full-2026-12-31/`.
