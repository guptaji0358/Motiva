# Progress

Last updated: 2026-12-12.

## Overall status

| Phase | Status | Evidence |
|---|---|---|
| Architecture planning and documentation | **done** (this pass) | Files in `new-feature/` |
| M01 Native icon PoC | **done** (2026-12-12). Gate G1 closed: bounded workspace (D-011). T09 outstanding. | research/EXPERIMENT_LOG.md, research/logs/ |
| M02 – M05 | partly implemented on unmerged branches (not on `main`); see the task table below | `scripts/src/workspace/`, `scripts/tests/Workspace*Tests.cpp` on branch `Claude/m06-t07-release-41304c` (2026-12-23 check) |
| M06 | T05 done; T07 open (2026-12-23) | `milestones/M06_RELIABILITY_AND_RELEASE.md`, T07 status line |
| Production code for this feature | **present** on the M02–M06 branches (not on `main`) | `git ls-files scripts/src/workspace` |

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
- NOT RUN: T04–T08 (writes, need explicit approval per D-018), T09 (DPI/second monitor).
- Gate G1: **not yet decided**. Q-01 (off-screen) and Q-02 partly answered (desktop view acquired on this build; off-screen untested).

## Next unblocked task

**M02-T01 — Value types and coordinate engine (pure).** See `milestones/M02_SPATIAL_ENGINE.md`.
M02 is unblocked by G1 (D-011). Do not start implementation until the M02 milestone and ROADMAP are consistent (done 2026-12-12). Writes to the real desktop still require approval (D-018).

## Task status (M01–M06)

Each task has a status line in its milestone file. This table summarises them.

| Milestone | Tasks | Done | Blocked |
|---|---|---|---|
| M01 | 10 | 0 | 0 |
| M02 | 7 | 0 | M01 gate G1 |
| M03 | 7 | 0 | M02 |
| M04 | 8 | 0 | M02 |
| M05 | 6 | 4 on unmerged branches (T01-T04, unit tests); T05 partial, T06 not run | G3 and G4 not met; T05/T06 need approval (D-018) |
| M06 | 7 | 1 (T05) | M01–M05; T07 waits on user decisions |

## User decisions (2026-12-23) — recorded in DECISIONS.md

Recorded as accepted by the user. Acceptance is not implementation: none of the design below is built here.
- D-010 layout in SQLite (schema and location still to design; see DECISIONS).
- D-012 accepted; D-013 accepted (hybrid = switch, not a third layout).
- D-014 accepted (identity and candidate rename). O-ID-1 and O-ID-2 remain open.
- D-015 accepted (one smart group per item in v1). Q-07 answered.
- D-016 accepted (off by default until G6). D-017 accepted (place new items only when enabled).
- Q-06 accepted (never change Auto arrange or Align to grid without consent).
- G6 policy: BLOCKED until blockers are resolved (RISKS_AND_LIMITATIONS "G6 blockers").

Live-test approvals under D-018 (approval to execute; nothing executed under these yet):
- M06-T01 Explorer restart soak: APPROVED 2026-12-23.
- M06-T03 hardware test: APPROVED 2026-12-23.
- M06-T04 hardware test: APPROVED 2026-12-23.

Still open: Q-08 (Windows build support matrix). Remaining O-ID-1, O-ID-2 and D-019 limitation (see RISKS).

## M01 result and Gate G1 recommendation (2026-12-12)
- T01 PASS, T02 PASS (24 items), T03 PASS (auto-arrange OFF, align-to-grid ON), T08 PASS (own items removed).
- T05 FAIL: set to (100,100) read back (112,124), snapped to grid. Not changed (D-008).
- T06 FAIL: position moved across Explorer restart.
- T07 FAIL: off-screen (-5000,-5000) not retained across restart (302,0 after restart).
- SIDE EFFECT: 22 of 24 desktop icons moved during the Explorer restarts. Not restored yet. Restoring needs your approval (separate write).
- T09 NOT RUN (second monitor / DPI change not available).
- **Gate G1 recommendation: do NOT proceed with an unlimited native canvas. Adopt the bounded-workspace fallback (D-011).** Reason: off-screen positions are not retained (Q-01 answered: no, on this machine). Visible positions are only approximate with align-to-grid on, and Explorer restart reflows the desktop (affects R-01, R-02, R-11).
- Q-02 answered for this build: the desktop IFolderView is acquirable and enumerable (T01/T02 PASS). Q-03 (DPI / precision) only partly answered: 96 DPI observed; precision not tested beyond the snap.
- Decision pending from user: Q-05 (accept bounded workspace as v1). M02 is blocked until the user answers.
- Restore request pending: positions of 22 icons from `research/logs/poc-2026-12-12-snapshot-before.log`.
- **User decision (2026-12-12): leave the 22 moved desktop icons as they are. No restore write.** The original positions remain in research/logs/poc-2026-12-12-snapshot-before.log for reference.

## Gate G1 closed (2026-12-12)
- Decision: **bounded-workspace fallback accepted (D-011, Q-05).** User: "implementation decision, not a change to the product vision; keep extensibility for larger workspaces; keep independent and connected modes within validated Shell capabilities."
- Evidence: T01, T02, T03, T08 PASS; T05, T06, T07 FAIL (snap to grid, not retained across restart, off-screen not retained). T09 NOT RUN.
- **M01 acceptance-criteria deviation (recorded, not hidden):** M01 requires "no item on the desktop other than the test item changed". 22 of 24 original icons moved across the Explorer restarts. The user chose to leave them as is (2026-12-12). Restore source: research/logs/poc-2026-12-12-snapshot-before.log.
- **T09 outstanding compatibility validation:** DPI and second-monitor behaviour not tested. Needs a suitable multi-monitor test environment. Recorded as NOT RUN. Not an M02 blocker (per user).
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
