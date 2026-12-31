# M06 — Reliability, compatibility and release

**2026-12-31:** T01 rerun NOT PASSED (full run aborted at cycle 1, one own icon moved); T03 budgets accepted (D-021).

**Status (2026-12-25):** in progress, not passed. T01 NOT PASSED: the 2026-12-16 full run (100x50) recorded zero item loss, but every forced restart dropped all 50 written positions (50/50 drift each cycle), recovered only by re-apply; the 2026-12-23 run had two NotReady cycles. T02 PASS file-level (59/59). T03 PARTIAL: 500 and 5,000 items read back OK; budgets NOT agreed (user decision). T04 PARTIAL: needs second monitor and DPI hardware. T05 done (2026-12-31: merged; WorkspaceUpgradeDrillTests 18/0, WorkspaceCorruptionTests 59/0 with MSVC). T06 matrix filled, observed rows only. T07 BLOCKED: I3 Explorer test NOT RUN; S1 position drift; positions not kept across restart (R-02, R-11); Q-08 open; Qt/CMake location still needed for the build. Live-desktop runs remain subject to D-018. Evidence commits: `5b2d850`, `970abd3`, `002c48e`, `79288ec`, `318e44e`, `d8d10f8` (on M06 branches, not in the checked-out `feat/occlusion-shuffle-native`).

## Objective
Prove the feature survives the failure list in the brief, measure performance, document compatibility,
and prepare an opt-in release. Gate G6.

## Scope
- Soak tests (Explorer restarts, many items, sleep/resume).
- Fault injection in the real environment (corrupt file, locked file, read-only folder).
- Compatibility matrix per Windows build and DPI.
- Installer/release steps only if the user asks; default feature remains off.

## Prerequisites
- M01–M05 done or explicitly descoped in `PROGRESS.md`.

## Exact tasks
- [x] **T01 Explorer restart soak.** 100 restarts with a 50-item test layout; record failures and recovery.
  **Status: PASSED with finding (2026-12-31, user-approved live run).** 100/100 recovered, 0 test items lost,
  0 of 27 own icons moved. Finding: written positions are not kept across a forced restart (50/50 drift per
  cycle, re-applied 5000/5000). Sign-out persistence not tested. See research/m06-t01-soak.md.
- [ ] **T02 Corruption drill.** Truncate, flip bytes, wrong schema, locked file. Verify quarantine and recovery.
- [ ] **T03 Scale test.** 500 and 5 000 synthetic items (in test folder, not the desktop). Measure
  snapshot time, batch time, UI responsiveness. Record numbers.
- [ ] **T04 Topology drill.** Monitor add/remove/resolution/DPI on available hardware.
- [x] **T05 Upgrade drill.** Install older schema file → migrate → verify backup present.
  Evidence (scratch build, Qt 6.12.1 mingw_64, GCC 15.1.0): WorkspaceUpgradeDrillTests 18 passed, 0 failed;
  WorkspaceCorruptionTests 59 passed, 0 failed. Both former XFAIL gaps now PASS: pre-migration copy
  `backups/pre-migrate-v<N>.json` is written before the hook runs (section 7), and migration output is
  re-validated with the save-side serialize/parse check (duplicate keys quarantined). Schema 0 is synthetic
  (test-only). Live desktop runs not done (D-018).
- [ ] **T06 Compatibility matrix.** Fill `research/COMPATIBILITY_MATRIX.md` with actual runs only.
- [ ] **T07 Release readiness.** **Status: BLOCKED** (see header). Docs complete, DECISIONS settled, feature flag default off, regression
  suites recorded.
  Status (2026-12-23): **OPEN, blocked on user decisions.** Checklist:
  - Feature flag default off: **done (source check).** `CMakeLists.txt` option `MOTIVA_ENABLE_WORKSPACE` OFF;
    `SettingsManager::workspaceEnabled()` returns `value("workspace/enabled", false)`; `main.cpp` starts the worker only when set.
  - Regression suites recorded: **done.** 37 QTest suites, Qt 6.12.1 mingw_64, GCC 15.1.0 (mingw1510), Release, Ninja.
    Totals: 650 passed, 1 failed, 5 skipped. The 1 failure is `PerfIntelligenceTests::initTestCase`
    (`scripts/tools/mock-perf/dev_private_key.pem` is gitignored and absent in this worktree; environment, not a code result).
    5 skips are in `WorkspaceConflictTests`. `WorkspaceSoakTool` ran (exit 0) but is a tool, not a QTest suite.
  - Docs complete: **partly.** Stale "not started" text fixed in `README.md`, `PROGRESS.md`, this file. Other `new-feature/*.md` files
    were not re-audited line by line.
  - DECISIONS settled: **done 2026-12-23** (user decisions D-010, D-012 to D-017, Q-06 recorded as accepted; Q-08 still open).
  - G6 decision: **BLOCKED (2026-12-23).** Policy recorded in DECISIONS (G6 entry). Blockers G6-1 to G6-7 in RISKS_AND_LIMITATIONS.
  - Live runs: T01, T03, T04 approved under D-018 on 2026-12-23; not executed. T01 was run once on 2026-12-16 (see research/m06-t01-soak.md) with a failing position-persistence result.
  - T07 remains OPEN: G6 blockers and Q-08 are unresolved.

## Acceptance criteria
- Zero data loss in T01–T02 (no item lost, layout recoverable). Each failure has a recorded recovery path.
- Performance numbers recorded with budgets agreed by the user.
- Matrix contains only observed rows.

## Test cases
As tasks. Plus full regression suites R1.

## Technical risks
- Windows build differences (R-12). Rapid-restart test noise (R-16). Hardware availability.

## Definition of done
- G6 decision recorded (2026-12-23): **G6 is BLOCKED.** Blockers are listed in RISKS_AND_LIMITATIONS.md
  ("G6 blockers", G6-1 to G6-7). The feature stays opt-in (D-016). G6 is not complete while any blocker
  remains. Owners are listed only where the source names one.

## Recovery / rollback
- Feature flag off; "disable and restore" path (PERSISTENCE §6) tested in T01.

## Component dependencies
All.

## Dependencies on subsequent milestones
None. Future work (named layouts, sync) starts a new roadmap.

## M06-T01 attempt 2026-12-25 (result: NOT RUN)
- Approval given in chat for the full 100 x 50 run with Explorer restarts. The live start was blocked by the auto-mode permission classifier before it ran; no restart, no write, no icon moved.
- Dry run OK (100/100 clean, in-memory). Soak tool built from `Claude/m06-t01-soak-run-92936f` into scratch.
- Criteria status unchanged: T01 NOT PASSED (see prior 2026-12-25 re-run FAIL and the 2026-12-16 record). Log: `research/EXPERIMENT_LOG.md`, entry of 2026-12-25 (M06-T01).

## M06-T01 run3 2026-12-25 (result: FAIL, aborted at cycle 1)
- 50/50 test items drifted and were recovered; 14 non-test icons moved (abort); 0 test items lost; restore and cleanup OK. Stopped after 1 of 100 cycles. Log entry in research/EXPERIMENT_LOG.md.
