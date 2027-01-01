# Progress

## Merge of 2027-01-01

- TASK-032 and TASK-033 merged into `integrate/remaining-tasks`; Qt 6.12.1 MSVC build (option off and on) and 41 QTest suites pass (810/0/0).
- G6 stays blocked: no app code writes positions yet, and no live restart has tested the restore.

## Verification of 2027-01-01

- Regression: 2027-01-01, `integrate/remaining-tasks` `245a05b`, Qt 6.12.1 msvc2022_64: 40 QTest suites, 800 passed, 0 failed, 0 skipped; NativeAbiCheck passed, cargo test 3/0. Scratch build, app built with the workspace option OFF and ON.
- I3 run 2027-01-01 (1 restart, 1 item, user approved): item survived, its position drifted and was recovered by re-apply, 0 of 27 own icons moved. Log: research/logs/i3-explorer-restart-2027-01-01/.
- Decisions (D-022): G6 stays blocked until the app re-applies positions; S1 = 100x50; storage moves to SQLite.
- Not run: second monitor drills, second PC, installer, deploy.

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

## Run of 2026-12-31 (branch integrate/remaining-tasks, local)

- TASK-018: ViewportInputController is out of scope for v1 (D-021). The M03-T07 unplug/primary drill still needs a second monitor.
- TASK-020: Conflict rules O-T06-1..5 decided (D-020) and implemented, unit tests pass; NTFS file ID is not wired into the app. Region outline since observed (see above).
- TASK-023: 2026-12-31: full 100x50 live run passed after harness fixes: 100/100 restarts recovered, 0 test items lost, 0 of 27 own icons moved. Finding: all 50 test positions drift on every forced restart and are recovered by re-apply (5000/5000). Accepted as passed by the user's delegation. Committed (`3114080`, `245a05b`).
- TASK-025: T03 budgets accepted (D-021); T05 upgrade drill done (merged, tests pass); T04 topology stays PARTIAL (one monitor).
- TASK-026: Matrix has observed rows only; supported builds = tested builds (D-021). G6 stays BLOCKED (T01 passed with finding; other blockers open).
- TASK-030: All three branches merged into integrate/remaining-tasks and merged into origin/main as PR #14; the three later commits are not pushed.
- Soak run folders: D:\MotivaSoakRuns (not in the repository).
- Sections below are older and may be superseded by this one.

Last updated: 2026-12-27 (final status of the 2026-12-25 to 2026-12-27 live-run sessions; see "Final status (2026-12-27)").

## Final status (2026-12-27)

Live runs on the real desktop were done session by session. Results below are from commits and session reports, not a full re-run.

| Item | Result | Evidence |
|---|---|---|
| M01 T05–T07 | FAIL (grid snap, position not kept, off-screen not kept) | 2026-12-12 logs |
| M01 T09 DPI | 100 % and 125 % read-backs FAIL (observed 90,102 and 112,124); T08 cleanup PASS; second monitor NOT RUN | `new-feature/research/logs/poc-2026-12-25-*` |
| M03 T07 | NOT RUN (needs a second monitor) | — |
| M04 T08 scenario 2 | OBSERVED 2026-12-31 with a seeded test region, also after an Explorer restart | Live run of 2026-12-31 |
| M05 still-frame overlay | FIXED (`46fc122`); 2026-12-31: seen with gate on, normal wallpaper with gate off. The opaque fill hides the wallpaper | `9ee4b36`, `b3973b0` |
| M05 T06 hit-test | PARTIAL: left-click works with gate on and off; rubber-band and right-click REFUSED by the File Explorer grant | `e97603d`, `6cf4e03` |
| M06 T01 soak | PASS with finding (live 2026-12-31, 100x50): positions drift on every forced restart, re-apply recovers | research/m06-t01-soak.md |
| Dropdown popup fix | Committed `008d325` (not pushed). Bug NOT reproduced; Theme and Monitor work | — |

## Verification pass (2026-12-27, separate sessions)

Read-only or offscreen work only. No live desktop run, soak or multi-monitor step was done.

| Item | Result | Status |
|---|---|---|
| Regression matrix (7 suites + full app build) | PASS, 0 failures. Qt 6.12.1 MinGW, GCC 15.1.0 (matrix names 6.12.0 / MinGW 13.1, not installed). `VdWindowTests` skipped its only case (needs a real desktop). Logs `new-feature/research/logs/regression-2026-12-27-*` | Verified (session report). Not committed |
| M04-T08 scenario 2 still-overlay test | `StillOverlayTests` added: control PASS; still-frame case XFAIL, reproduces the overlay not being presented after a still frame. Not the live check. Remove the XFAIL marker once the fix lands | Verified offscreen. `StillOverlayTests.cpp` committed and pushed (M04 session). Its `CMakeLists.txt` target block is still uncommitted |
| Git review and stale notes | No real secrets (8 hits = identifiers/test path). Stale: HEAD hash in this file, memory index HEAD/pass date, suite-count wording ("seven suites" vs about 36 CMake targets), `lias.md` dated log | Report only. No edits made |
| Release readiness, `Claude/m06-integration` (read-only) | Deploy guard, extension ID, native-host paths and secret exclusion checked by reading. Build, deploy dry run and the 25 changed installer files NOT verified | Partial. Commit `0aeb8d9` (restore `scaling.svg`, `startup.svg`) kept on the user's decision and pushed with the branch. `Claude/m06-integration` pushed to origin (356 commits) and PR [#11](https://github.com/guptaji0358/Motiva/pull/11) opened into `main`. CI not checked, not merged |

Git: `.gitignore` committed as `db17ed6` and pushed (regression session, plain git on the user's instruction). The user's "push all" pushed the M04 test file; `EXPERIMENT_LOG.md` is no longer modified. `StillOverlayTests` CMake target pushed as `a67edce`. `GlDropdownTests` CMake target committed locally as `c3b0e55` (not pushed). No open commit items remain from this pass.

Housekeeping: the experiment-log working copy was restored to its last commit (2026-12-27). A saved copy of the 6 uncommitted lines is in the session scratchpad.

Note on approvals: several desktop runs were approved in chat; one run session took an approval relayed from another session, which was stopped and not used as approval.

Last updated line above supersedes the 2026-12-25 coordinator table below where they differ.

## Overall status

| Phase | Status | Evidence |
|---|---|---|
| Architecture planning and documentation | **done** (this pass) | Files in `new-feature/` |
| M01 Native icon PoC | **done** (2026-12-12). Gate G1 closed: bounded workspace (D-011). T09 partly run 2026-12-25: 100 % and 125 % read-backs FAIL (grid snap); T08 PASS; multi-monitor NOT RUN. | research/EXPERIMENT_LOG.md, research/logs/ |
| M02 – M06 | M02 done (workspace suites 125/125 reported). M03–M04 done with live checks NOT RUN. M05 T01–T04 implemented (unit tests); T05/T06 need approval. M06 partial: T01 soak PASSED with finding (2026-12-31), T03/T04 PARTIAL, T07 BLOCKED | Task status table below, milestone files |
| Any production code for this feature | **present, default-off or not wired** | M02–M05 commits are on `origin/main` |

Rule: a task is `done` only with recorded evidence (command output or user confirmation). Documentation
is not implementation.

## Planning pass checklist (2026-12-12)

- [x] Repository audit of named components (see `TECHNICAL_RESEARCH.md` §1)
- [x] Grep check for icon-positioning APIs in `scripts/` (none present)
- [x] Microsoft Learn / devblogs check for `SelectAndPositionItems` (search result only; full page not read)
- [x] All required documents created
- [x] Milestone files created with the required sections
- [ ] Full read of Microsoft Learn `IFolderView` pages (only search snippets read)
- [ ] Any experiment (none executed; see `research/EXPERIMENT_LOG.md`)

## M01 run log (2026-12-12)
- Tool: `scripts/tools/NativeIconPoc` (Rust; deviates from milestone's C++ file list by user request).
- T01 PASS · T02 PASS (24 items) · T03 PASS (auto arrange OFF, align to grid ON).
- Finding: `FindWindowSW` needs `SWC_DESKTOP`, not `CSIDL_DESKTOP`.
- NOT RUN: T06–T07 (not approved for the 2026-12-25 run), T09 multi-monitor (E-05). T09 DPI run 2026-12-25 done (see below).
- Gate G1: **not yet decided**. Q-01 (off-screen) and Q-02 partly answered (desktop view acquired on this build; off-screen untested).

## Session results (2026-12-25)

Coordinator run of six sessions. Results below come from session reports and were checked against git by the integration session. They are NOT verified by a build or a run in this checkout. Commits are local only; nothing is pushed or merged to `main`. This checkout's HEAD is `75b9d52` on `feat/occlusion-shuffle-native`.

- **S01 (M01/M02):** No code change. M01 done; T05–T07 recorded FAIL; T09 NOT RUN. M02 spatial engine (T01–T07) is in history: `Claude/m02-continue-e8fa13` and `Claude/m02-t07-finish-wiring` are ancestors of HEAD. Report said HEAD is `71a69ff` on its branch; the primary checkout is at `75b9d52`, so that handover is inaccurate. Memory commit `3dc3b0f` (`Claude/agitated-kalam-c86142`) records the Qt 6.12.1 kit at `D:\Library\Qt6`.
- **S02 (M03/M04):** No code change in the investigation. Test-only region hook planner and file logger committed as `68036a2` (`Claude/angry-galileo-f972d8`); live planner run NOT exercised. M03: T01–T06 recorded pass from 2026-12-14 unit runs; T07 unplug and primary change NOT RUN (one display). M04: T01–T07 recorded pass; T08 scenarios 1, 3, 4 pass as live observations; scenario 2 NOT RUN (region manager has no desktop side effect). M04-T06 rules O-T06-1 to 5 open. ViewportInputController has no task definition. Qt 6.12 not installed in that session, so suites were not rerun.
- **S03 (M05):** Four read-only investigations. D-019 option A accepted; commits `28d28aa` (DECISIONS) and `c47683e` (memory) on `Claude/nostalgic-mclaren-f56200`. Overlay gate is `m_videoFrameSeen` (`D3DWallpaperRenderer.h:232`). No transparency, non-activate or hit-test flags on the ambient window, so no input path. Ambient-off path logs nothing. T05 and T06 live runs NOT RUN; each needs per-run approval (D-018). Merge of M05 branches not decided.
- **S04 (M06):** No code change; nothing committed. R-02 mechanism identified: icon positions are stored in `HKCU\Software\Microsoft\Windows\Shell\Bags\1\Desktop`, value `IconLayouts`, as float32 grid pairs (column, row). One move of `verification.txt` (207,612 → 302,612 → restored) was read back; restore matched the snapshot with 0 byte differences. Name-to-record link is inferred from coordinates. Single display, 125% scale, icon size 48 only. R-11 mitigated by clamping in `CoordinateEngine.cpp`. S1 (500-item soak with restarts) NOT RUN. Q-08 needs a build/DPI list. T04 single monitor only. T07 open.
- **S05 (deferred):** D1–D6 preparation doc `new-feature/validation/DEFERRED_VALIDATION_PREP.md` committed as `7e636ff` (`Claude/nervous-wilson-f0a79a`). Hardware on this laptop: one 1920x1080 display at 125%, on AC, Windows 11 Home, one Intel UHD adapter. No deferred test run.
- **S06 (integration review):** Reviewed S01/S03/S04/S05 outputs by git and source checks and dry-run merges only. `Claude/m06-integration` is a fast-forward of main with 236 commits and merges cleanly with the other two M06 lines. `Claude/m06-t07-release-41304c` carries the release docs and is not in main. Problems: `m06-integration` deletes `website/Assets/icons/scaling.svg` and `startup.svg`; the M0x branches are 157–243 commits ahead of main, so they branch from an older base. Restore commit `c49dd93` on local `integrate/restore-website-svgs` (not pushed). No build or test suite run.

**Still NOT RUN in any session:** live T05/T06 (M05), M04-T08 scenario 2, M03-T07 unplug/primary, M06 soak and scale budgets, M06-T04 topology, T09 DPI, S1, deferred D1–D6, the regression matrix, and any full build.

## Next unblocked task

No unblocked task is safe to start without approval. The first live step is **M05-T05** (needs per-run approval, D-018). Writes to the real desktop still require approval (D-018).

## Task status (M01–M06)

Each task has a status line in its milestone file. This table summarises them.

| Milestone | Tasks | Done | Blocked |
|---|---|---|---|
| M01 | 10 | Closed on fallback (T01, T02, T03, T08 PASS; T05–T07 FAIL; T09 DPI 100 % and 125 % read-backs FAIL; multi-monitor NOT RUN) | — |
| M02 | 7 | 7 (100 % scale and second-monitor checks NOT RUN) | — |
| M03 | 7 | 6, T07 partial (unplug and primary change NOT RUN); ViewportInputController out of scope for v1 (D-021) | — |
| M04 | 8 | 7, T08 partial; T06 rules decided (D-020), region observed 2026-12-31; G4 closed on fallback | — |
| M05 | 6 | 4 (T01-T04, unit tests, on `origin/main`); T05 partial; T06 partial (OFF-run notes, `88602c1`) | T05/T06 live runs need approval (D-018). Overlay under video: D-019 option A accepted 2026-12-25 (stays hidden; documented limitation) |
| M06 | 7 | T01 PASSED with finding; T02 PASS file-level (59/59); T03 budgets accepted (D-021); T04 PARTIAL; T05 done; T06 observed rows; T07 BLOCKED | T04 hardware; app re-apply after restart, SQLite storage (D-022) |

Evidence for M06 rows is in the commits named above (on `origin/main` and on the `Claude/funny-panini-846904` line). Not re-verified in this pass.

## Open decisions waiting on the user

- Approval for the M05-T05 and T06 real-desktop runs (D-018). Not approved.
- M04-T08 scenario 2 and M03-T07 unplug/primary runs: per-run approval (D-018); M03-T07 also needs a second monitor.
- Q-08 Windows support matrix (only build observed: 10.0.26300).
- S1: approve a 500-item soak in a test folder with repeated restarts?
- M06-T03: agree performance budgets for 500 and 5,000 items (user decision).
- T04: second-monitor and DPI hardware, or accept PARTIAL.
- M06-T07: Qt/CMake location for the build; integration candidate (`Claude/m06-integration` vs `integrate/m01-m06-session-results` vs `Claude/m06-t07-release-41304c`); website SVG deletions (`scaling.svg`, `startup.svg`) keep or restore.
- 0.45–0.95 s host stall at 5000 items (M06-T03): investigate or accept.
- M04-T06 open rules O-T06-1 to 5; ViewportInputController task definition or out-of-scope.
- Integration candidate: `Claude/m06-integration` vs `integrate/m01-m06-session-results` vs the M06 release branch; website SVG deletions (`scaling.svg`, `startup.svg`) on `m06-integration`.
- Commit approach: LIAS `git-commit-push` refuses with PROJECT_MISMATCH; approve `--rebind` or continue with plain git.
- Overlay under video (D-019): decided, option A (see below).

## User decisions (2026-12-23), recorded in DECISIONS.md

Recorded as accepted by the user. Acceptance is not implementation: none of the design below is built here.
- D-010 layout in SQLite (implemented 2027-01-01, TASK-033; see DATA_MODEL).
- D-012 accepted; D-013 accepted (hybrid = switch, not a third layout).
- D-014 accepted (identity and candidate rename). O-ID-1 and O-ID-2 remain open.
- D-015 accepted (one smart group per item in v1). Q-07 answered.
- D-016 accepted (off by default until G6). D-017 accepted (place new items only when enabled).
- Q-06 accepted (never change Auto arrange or Align to grid without consent).
- G6 policy: BLOCKED until blockers are resolved (RISKS_AND_LIMITATIONS "G6 blockers").


## M01 result and Gate G1 recommendation (2026-12-12)
- T01 PASS, T02 PASS (24 items), T03 PASS (auto-arrange OFF, align-to-grid ON), T08 PASS (own items removed).
- T05 FAIL: set to (100,100) read back (112,124), snapped to grid. Not changed (D-008).
- T06 FAIL: position moved across Explorer restart.
- T07 FAIL: off-screen (-5000,-5000) not retained across restart (302,0 after restart).
- SIDE EFFECT: 22 of 24 desktop icons moved during the Explorer restarts. Not restored yet. Restoring needs your approval (separate write).
- T09 DPI run 2026-12-25 (single monitor): 100 % (DPI 96) target (100,100) observed (90,102); 125 % (DPI 120) observed (112,124). Both FAIL (grid snap). Multi-monitor NOT RUN.
- **Gate G1 recommendation: do NOT proceed with an unlimited native canvas. Adopt the bounded-workspace fallback (D-011).** Reason: off-screen positions are not retained (Q-01 answered: no, on this machine). Visible positions are only approximate with align-to-grid on, and Explorer restart reflows the desktop (affects R-01, R-02, R-11).
- Q-02 answered for this build: the desktop IFolderView is acquirable and enumerable (T01/T02 PASS). Q-03 (DPI / precision) only partly answered: 96 DPI (100 %) and 120 DPI (125 %) observed; both read-backs snapped to the grid, not to target.
- Decision pending from user: Q-05 (accept bounded workspace as v1). M02 is blocked until the user answers.
- Restore request pending: positions of 22 icons from `research/logs/poc-2026-12-12-snapshot-before.log`.
- **User decision (2026-12-12): leave the 22 moved desktop icons as they are. No restore write.** The original positions remain in research/logs/poc-2026-12-12-snapshot-before.log for reference.

## Gate G1 closed (2026-12-12)
- Decision: **bounded-workspace fallback accepted (D-011, Q-05).** User: "implementation decision, not a change to the product vision; keep extensibility for larger workspaces; keep independent and connected modes within validated Shell capabilities."
- Evidence: T01, T02, T03, T08 PASS; T05, T06, T07 FAIL (snap to grid, not retained across restart, off-screen not retained). T09: DPI 100 % and 125 % FAIL (snap); multi-monitor NOT RUN.
- **M01 acceptance-criteria deviation (recorded, not hidden):** M01 requires "no item on the desktop other than the test item changed". 22 of 24 original icons moved across the Explorer restarts. The user chose to leave them as is (2026-12-12). Restore source: research/logs/poc-2026-12-12-snapshot-before.log.
- **T09 compatibility validation:** DPI 100 % and 125 % tested 2026-12-25 (both read-backs FAIL, snap to grid). Second-monitor behaviour still NOT RUN and needs a multi-monitor environment. Not an M02 blocker (per user).
- Probe `scripts/tools/NativeIconPoc/` is non-production. Commit status: see the M01 commit note below.
- Commit: **pending.** LIAS git-commit-push refused (PROJECT_MISMATCH: database belongs to another project path). Needs the user's decision on `--rebind` or plain git.

## M02-T01 (2026-12-12)
- Value types and pure coordinate engine implemented; test `WorkspaceCoordinateTests`: **12 passed, 0 failed, 0 skipped** (Qt 6.12.1, mingw1510 GCC 15.1.0, Release).
- Full output and file list: `milestones/M02_SPATIAL_ENGINE.md`, section "M02-T01 result".
- Changes are uncommitted in worktree `friendly-herschel-53d2d7` (branch `Claude/friendly-herschel-53d2d7`). Real desktop not touched.
- Toolchain note: the 6.12.0 MinGW kit is not installed; the test used 6.12.1 + GCC 15.1.0.
- Next: M02-T02 (workspace model and state manager).

## M02-T02..T04 (verified 2026-12-12)
- T02 PASS (WorkspaceModelTests 19/19), T03 PASS (WorkspacePersistenceTests 23/23), T04 PASS (WorkspaceRecoveryTests 12/12). Commits 8c367a1, 3f9e794, 0c485c1 on a detached HEAD in worktree `friendly-herschel-53d2d7`; not yet on a branch.
- Grep gates (TEST §3): PASS (0 matches). Fault-injection (TEST §4): 12/16 covered, disk-full partial, 4 shell-side cases deferred to T07.
- T07 shell adapters: PARTIAL, 40801b3 on `Claude/m02-t07-shell-adapters`, 18/18 PASS. I1 read-only run done (zero writes, log research/logs/i1-readonly-2026-12-12.log). Flag wiring not done.
- T06 reconciler: 5b3520c on `Claude/m02-t06-reconciler`, 15/15 PASS.
- Still open: T05 in progress in another session (`modest-haibt-67c7a4`).

## M02 consolidation and T07 (2026-12-12)
- T01-T07 consolidated on `Claude/m02-continue-e8fa13`. Workspace suites: 124 passed, 0 failed (7 suites). Details: `milestones/M02_SPATIAL_ENGINE.md`, section "M02 consolidation and T07 finish".
- T07 done (2026-12-13): `workspace/enabled` (default off) gates a read-only `ShellWorker` started from `main.cpp` under `MOTIVA_ENABLE_WORKSPACE`, stopped on exit. Motiva builds with the option ON (84 steps) and OFF (73 steps), Qt 6.12.1 / GCC 15.1.0. Suites 124/124 PASS. Desktop run with the flag on: NOT RUN.
- T08/T09: no M02 task definitions exist in the milestone spec. Nothing recorded as done. DPI and second monitor: NOT RUN.
- No real-desktop writes (D-018).

## M02-T07 finish (2026-12-13)
- Branch `Claude/m02-t07-finish-wiring` (from 4598160). Startup wiring, build check and seven suites verified; details in `milestones/M02_SPATIAL_ENGINE.md`, section "M02-T07 finish".
- Builds: workspace ON and OFF both link `Motiva.exe`. Suites: 124 passed, 0 failed.
- T08/T09: still no M02 task definitions in the spec; none recorded. DPI and second monitor: NOT RUN.
- No real-desktop writes or reads in this session (D-018).

## M02 incomplete-items closure (2026-12-13)
- Deferred fault-injection cases closed by existing shell adapter tests. Disk-full partial closed with a real temp-write-error test. Seven suites: 125 passed, 0 failed. Details: `milestones/M02_SPATIAL_ENGINE.md`, section "M02 incomplete-items closure".
- Still NOT RUN: flagged worker on the real desktop; DPI and second-monitor checks.

## M02-T07 flagged desktop run (2026-12-13)
- Flagged build (ON, 84 steps) ran twice on the real desktop, about 40 s each, with `workspace/enabled` set temporarily and then removed. No crash. Worker start NOT CONFIRMED (no `[Workspace]` line in logs). Details: `milestones/M02_SPATIAL_ENGINE.md`, section "M02-T07 flagged desktop run".
- Still NOT RUN: DPI and second-monitor checks; real full-disk simulation.

## M02 full-disk test (2026-12-13)
- Real full-disk run on an 8 MB virtual NTFS volume: `saveLayoutFile` returned TempWriteError, target unchanged, save after freeing space Ok. PASS. Details: `milestones/M02_SPATIAL_ENGINE.md`, section "M02 full-disk test".
- Still NOT RUN: DPI and second-monitor checks.

## M02 DPI run at 150 % (2026-12-13)
- Flagged build at 150 % scale: `ShellWorker started (read-only)` logged, no crash. Details: `milestones/M02_SPATIAL_ENGINE.md`, section "M02 DPI run at 150 %".
- Still NOT RUN: 100 % scale and second-monitor checks.

## M05 state reconciliation (2026-12-15)
- Earlier rows above ("M05 not started") were true only for this branch. M05 work exists on **unmerged** branches; nothing is on `main`:
  - T01 AmbientSceneEngine: `708e205` (Claude/m05-t01-ambient-engine-d2b6ec), pure, not in the main build.
  - T02 sink + null sink: `5908cac` (Claude/m05-t02-sink-3703b2), pure.
  - T03 renderer hook: `d6ef7f4` (Claude/m05-t03-renderer-hook-7e3c47), CPU still frame, default-off, D-019. Not drawn under video.
  - T04 coordinator: `3c02928` (Claude/m05-t04-coordinator-356a13), pure coordinator plus default-off `WallpaperWindow` sink. No production binding (no monitor-ID source).
  - T05 live runs: `ffe2c41`, `7eac793`, `765c506` (Claude/m05-t05-live-regression-fb1d6f). **Incomplete**: baseline, restore and icon check PASS; steps 2-4 and 6 NOT RUN; step 5 (Explorer restart) NOT RUN because no attach happened.
- Re-verified here (2026-12-15, scratch build, offscreen, not live): T01 9/9, T02 9/9, T04 16/16, T03 overlay 12/12. Log: `research/logs/m05-unit-reverify-2026-12-15.txt`. The T01 test links M03/M04 sources (`MonitorViewportManager`, `SpatialRegionManager`), so the "pure, after M02" premise does not hold as built.
- Gates, evidence-based (superseded by "Gate decisions by user" below): **G3 not met** (Q-04 / D-012 still "proposed"; M03-T07 I4 partial: resolution and DPI PASS, unplug and primary NOT RUN). **G4 not met** (I2 on `Claude/m04-t08-live-i2-97c12e`: free move PASS, group move PASS, region NOT RUN, conflict observed only). G4 fallback is "limit to free placement".
- M05 T05 and T06 are **blocked**: real-desktop tests need explicit approval (D-018); the overlay is still hidden under video (D-019, user decision); T04 has no production monitor-ID binding.
- Next unblocked M05 step: none that is safe without approval. Merging the M05 branches into this line needs the user's decision.
- No real-desktop writes or reads in this session.

## Gate decisions by user (2026-12-15)
- **G3 closed (user answer):** Q-04 answered yes. Independent viewports = shared icon layout plus an independent ambient background per monitor (D-012). I4 is recorded as partial with reasons (unplug and primary NOT RUN), which satisfies G3's "run or recorded NOT RUN" condition.
- **G4 closed on fallback (user answer):** accepted "free placement only". Regions and group move stay test-only; the region live test (I2 scenario 2) remains NOT RUN and is not approved.
- M05 T05 and T06 remain blocked by D-018 (real-desktop tests need explicit approval per run) and by D-019 (overlay under video). Not approved yet.
- Next M05 step: merging the M05 branches into this line, which the user has not yet decided.

## Merge status correction (2026-12-16)
- The M05 commits (`708e205`, `5908cac`, `d6ef7f4`, `3c02928`, `765c506`) are ancestors of `origin/main` (checked with `git merge-base --is-ancestor`). "Unmerged" and "merging not yet decided" in the dated sections above are historical.
- Status correction only. No tests were run.

## TASK-032: restore written positions after an Explorer restart (2027-01-01)
- Found first: production saved no layout and wrote no position (`ShellWorker` was read-only).
- Implemented: `PositionRestorer`, `WrittenPositionStore`, `ShellWorker::applyPositions()` /
  `notifyExplorerRestarted()`. PERSISTENCE_AND_RECOVERY section 10.
- Verified (Qt 6.12.1 MSVC): `WorkspaceRestoreTests` 13/0, ShellAdapter 18/0, Soak 19/0, Recovery 12/0,
  Persistence 24/0; `Motiva` builds with the workspace option ON and OFF. Full suite not run.
- Not verified: live desktop and real Explorer restart (NOT RUN, D-018). G6 stays BLOCKED until then.
- Open: no app feature calls `applyPositions()` yet.
