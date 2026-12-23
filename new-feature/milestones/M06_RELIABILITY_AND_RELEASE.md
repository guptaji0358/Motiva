# M06 — Reliability, compatibility and release

**Status:** not started. Blocked by M01–M05.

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
- [ ] **T01 Explorer restart soak.** 100 restarts with a 50-item test layout; record failures and recovery.
  Requires user approval; `NOT RUN` otherwise.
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
- [ ] **T07 Release readiness.** Docs complete, DECISIONS settled, feature flag default off, regression
  suites recorded.

## Acceptance criteria
- Zero data loss in T01–T02 (no item lost, layout recoverable). Each failure has a recorded recovery path.
- Performance numbers recorded with budgets agreed by the user.
- Matrix contains only observed rows.

## Test cases
As tasks. Plus full regression suites R1.

## Technical risks
- Windows build differences (R-12). Rapid-restart test noise (R-16). Hardware availability.

## Definition of done
- G6 decision recorded. If any blocker remains, the feature stays opt-in and the blocker is listed in
  RISKS with an owner.

## Recovery / rollback
- Feature flag off; "disable and restore" path (PERSISTENCE §6) tested in T01.

## Component dependencies
All.

## Dependencies on subsequent milestones
None. Future work (named layouts, sync) starts a new roadmap.
