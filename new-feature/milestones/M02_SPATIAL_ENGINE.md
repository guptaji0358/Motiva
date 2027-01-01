# M02 — Global spatial workspace engine

**Status (2026-12-16):** T01-T07 done. 100 % scale and second-monitor checks NOT RUN. See PROGRESS.md.

## Objective
Build the workspace model, pure coordinate mathematics, layout persistence with recovery, and a
reconciler that compares desired layout with shell snapshots — without yet managing multiple monitors.

## Scope
- Value types, coordinate engine (workspace ↔ shell ↔ monitor-local), DPI scaling.
- `WorkspaceStateManager` (in-memory model) and `LayoutPersistence` (SQLite, atomic; D-010).
- `WorkspaceRecoveryManager` (backups, quarantine, last-known-good).
- `ShellStateReconciler` (pure `reconcile()`), `IconIdentityResolver` (keys + rename candidates).
- `NativeDesktopIconProvider` and `NativeIconPositionController` **read/write adapters** (from M01 code,
  productionised), behind a feature flag, default off.

## Out of scope
- Multi-monitor viewports (M03), regions/groups/snapping (M04), ambient rendering (M05).

## Prerequisites
- M01 gate G1 closed: **bounded-workspace fallback accepted (D-011, 2026-12-12).** Findings in `research/`.
- Decision D-010 (layout in SQLite, accepted 2026-12-23) and D-014 (identity, accepted 2026-12-23). The SQLite schema and location are still to be designed before T03 and T05 start (see DECISIONS D-010).
- D-011 consequences: workspace bounds are data; positions clamped before any write (R-11); visible-only native writes; align-to-grid and auto-arrange are reported, not changed (D-008).
- The M01 probe is Rust and non-production. M02 adapters are new C++ code (see Exact tasks T07).

## Expected source files (new)
- `scripts/include/workspace/Types.h`, `CoordinateEngine.h`, `WorkspaceModel.h`,
  `WorkspaceStateManager.h`, `LayoutPersistence.h`, `WorkspaceRecoveryManager.h`,
  `ShellStateReconciler.h`, `IconIdentityResolver.h`, `NativeDesktopIconProvider.h`,
  `NativeIconPositionController.h`, `ExplorerLifecycleMonitor.h`
- `scripts/src/workspace/*.cpp` matching the above
- `scripts/tests/WorkspaceCoordinateTests.cpp`, `WorkspacePersistenceTests.cpp`,
  `WorkspaceReconcileTests.cpp`, `WorkspaceIdentityTests.cpp`
- Edit: `scripts/CMakeLists.txt` (add sources; feature flag), `scripts/tests/CMakeLists.txt` (test targets).
  Edit: `SettingsManager.h/.cpp` to add `workspace/enabled` (default false).

## Exact tasks
- [x] **T01 Value types and coordinate engine (pure).** DONE 2026-12-12, uncommitted, 12/12 PASS (see "M02-T01 result" below). Workspace ↔ shell px with origin and scale.
  Workspace bounds are a configurable value (not a constant) so a larger workspace can be added later.
  Tests: round trip, negative origin, 150 % scale, rounding, bounds clamp (positions outside bounds are clamped, never passed through).
- [x] **T02 Workspace model + state manager.** DONE (committed 8c367a1 on detached HEAD, worktree `friendly-herschel-53d2d7`), WorkspaceModelTests 19/19 PASS. Add/remove/move item, region placeholder. Change signals.
- [x] **T03 Layout persistence.** Save/load JSON, checksum, schema version, atomic replace. DONE (committed 3f9e794), WorkspacePersistenceTests 23/23 PASS. Storage moved from JSON to SQLite on 2027-01-01 (TASK-033), 24/24 PASS (incl. init/cleanup).
  Tests: fault-injection list (TEST §4) — audit done 2026-12-13, see "M02-T07 finish".
- [x] **T04 Recovery manager.** Quarantine, last-known-good, backup rotation (10), migration hook. DONE (committed 0c485c1), WorkspaceRecoveryTests 12/12 PASS.
- [x] **T05 Identity resolver.** Normalized key, rename candidates. Tests: unicode, commas, quotes, dupes. DONE (commit 0173ddb on `Claude/m02-continue-e8fa13`), WorkspaceIdentityTests 25/25 PASS.
- [x] **T06 Reconciler (pure).** DONE (commit 5b3520c, now 72b8119 on `Claude/m02-continue-e8fa13`), WorkspaceReconcileTests 15/15 PASS. `reconcile()` producing `ReconcilePlan`. Tests: all rows of the
  PERSISTENCE §3 table.
- [x] **T07 Shell adapters in production form.** Provider on STA thread; controller with verify. Code: fbcd67e on `Claude/m02-continue-e8fa13` (adapters from 40801b3). WorkspaceShellAdapterTests 18/18 PASS. Finish (2026-12-13, branch `Claude/m02-t07-finish-wiring` from 4598160): `workspace/enabled` (default off) gates a `ShellWorker` started in `scripts/main/main.cpp` under `#ifdef MOTIVA_ENABLE_WORKSPACE`; stopped with `stopAndJoin()` after `app.exec()`. Read-only: no `snapshot()` or write call is made from main.cpp. Verified: Motiva builds with the option ON and OFF; seven suites 124/124 PASS (see section below). NOT RUN: ShellWorker started on the real desktop (no read-only run with the flag enabled); DPI/second monitor.
  lifecycle monitor on `TaskbarCreated`. Gated behind `workspace/enabled`. Test: I1 read-only run recorded.
  Writes only visible positions (`SelectAndPositionItems`, `SVSI_POSITIONITEM`). Verify must accept grid-snapped results and report them (M01 T05).
  Explorer restart is a reconcile trigger; positions are not assumed retained (M01 T06/T07).

## Expected results / acceptance
- Bounds clamp: no coordinate outside the configured bounds is produced or written (U1).
- Grid-snapped verify is reported as a distinct result, not as a failure of the write (U2/I1).
- U1, U2, U3 suites pass (counts recorded). I1 read-only reconcile dry-run on the dev desktop produces a
  plan with zero writes (log recorded) — or `NOT RUN`.
- Existing suites still pass (R1).
- Feature flag off → no shell call made (verified by log absence).

## Test cases
As listed in TEST_STRATEGY §4 plus the table-driven reconcile cases.

## Technical risks
- Identity mismatch on shortcut vs. target (O-ID-1). R-08.
- Explorer restart during write (R-01).
- JSON size with thousands of items (DATA_MODEL limits).

## Definition of done
- All tasks checked with recorded test output.
- Grep gates (TEST §3) pass.
- `ARCHITECTURE.md` and `COMPONENT_CONTRACTS.md` updated to match what was built; differences recorded in `DECISIONS.md`.
- `PROGRESS.md` updated. Flag remains off by default.

## Recovery / rollback
- Feature flag off restores pre-feature behaviour (no code path runs).
- Corrupt layout → quarantine + last-known-good (tested).
- Removing the feature: delete the new `workspace/` folder and the CMake entries; no migrations to undo
  (layout file is separate).

## Component dependencies
Workspace core ← shell adapters (write-side only via controller). Pure engines have no dependencies.

## Dependencies on subsequent milestones
M03 needs `WorkspaceCoordinator` and the topology hook from M02's model. M04 needs regions/groups data
types from M02.

## M02-T07 I1 read-only run (2026-12-12)
- DONE, zero writes. Log: `research/logs/i1-readonly-2026-12-12.log`. Snapshot OK, 21 items, positions known for 21, auto-arrange off, align-to-grid off, virtual desktop 1536x864 at (0,0). Empty-model dry-run: 21 addedUnknown, 0 writes.
- Finding: the adapter does not initialise COM itself. The owner must call CoInitializeEx(COINIT_APARTMENTTHREADED) on the thread first. Without it, the first run returned NotReady (status 1). Recorded in NativeDesktopPort.h as an owner duty.
- Caveat: single run, dev machine only. DPI and second monitor (T09) not covered.

## M02-T07 (2026-12-12, partial)
- Pure: `ShellPort.h`, `NativeIconPositionController.*`, `ExplorerLifecycleMonitor.*`. Tests `WorkspaceShellAdapterTests` 18/18 PASS (fake port, no Win32).
- Native: `NativeDesktopPort.*` syntax-checked with MinGW (0 warnings). Not run against the desktop.
- Not done: I1 read-only dry-run on the desktop (not run), SettingsManager `workspace/enabled`, app CMake entries, dedicated STA thread.

## M02-T06 (2026-12-12)
- `ShellStateReconciler.h/.cpp` + `WorkspaceReconcileTests` (15/15 PASS). Pure; report-only by default; writes only with applySavedLayout.
- Not done in T06: rename candidates (T05 matcher not yet wired into the plan), free-slot placement for new items (reported as pendingPlacement only).

## M02-T02..T04 verification (2026-12-12)
- Built in a scratch dir (not the repo) from worktree `friendly-herschel-53d2d7` (detached HEAD, commits 8c367a1, 3f9e794, 0c485c1): Qt 6.12.1 mingw_64, GCC 15.1.0 (mingw1510_64), Release, Ninja.
- WorkspaceCoordinateTests 12/12 PASS (T01), WorkspaceModelTests 19/19 PASS (T02), WorkspacePersistenceTests 23/23 PASS (T03), WorkspaceRecoveryTests 12/12 PASS (T04). 0 failed, 0 skipped.
- Grep gates (TEST §3) run 2026-12-12 on `scripts/src/workspace` and `scripts/include/workspace`: 0 matches for LVM_/SysListView32, Binary Rain includes, VdDesktopChrome, and shobjidl/objbase/windows.h. PASS.
- Fault-injection audit (TEST §4, persistence and recovery rows): 12 of 16 covered by named tests (torn write, read-only, checksum, schema too new/old, truncated JSON, duplicate key, empty file, 10 000 items, unicode/commas/quotes, recovery rotation). Partial: disk full (only a generic AfterTempWrite injected fault, not a simulated write error). Not covered, deferred to T07 (shell adapters): shell not ready, E_ACCESSDENIED, verify mismatch, batch abort threshold.
- The T02–T04 commits are on a detached HEAD and not on a branch.

## M02-T01 result (2026-12-12)
- Files (uncommitted, worktree `friendly-herschel-53d2d7`): `scripts/include/workspace/Types.h`, `scripts/include/workspace/CoordinateEngine.h`,
  `scripts/src/workspace/CoordinateEngine.cpp`, `scripts/tests/WorkspaceCoordinateTests.cpp`, new target in `scripts/tests/CMakeLists.txt`.
  No Win32/COM includes. No `Types.cpp` needed (value types are header-only). `scripts/src` and `scripts/include` existing files untouched; app `CMakeLists.txt` untouched (the engine is not yet in the Motiva target).
- Toolchain: the 6.12.0 MinGW kit named in the workflow is not installed (`C:\Qt\6.12.0` has only `msvc2022_64`). Built with Qt 6.12.1 `C:\Qt\6.12.1\mingw_64` and `C:\Qt\Tools\mingw1510_64` (GCC 15.1.0), Release, Ninja. MinGW 13.1 was not used.
- Test output (`WorkspaceCoordinateTests.exe -o ...,txt`, exit 0):

```
********* Start testing of WorkspaceCoordinateTests *********
Config: Using QtTest library 6.12.1, Qt 6.12.1 (x86_64-little_endian-llp64 shared (dynamic) release build; by GCC 15.1.0), windows 11
PASS   : WorkspaceCoordinateTests::initTestCase()
PASS   : WorkspaceCoordinateTests::roundTripAtUnitScale()
PASS   : WorkspaceCoordinateTests::roundTripAt150Percent()
PASS   : WorkspaceCoordinateTests::negativeOriginRoundTrip()
PASS   : WorkspaceCoordinateTests::scale150Percent()
PASS   : WorkspaceCoordinateTests::rounding()
PASS   : WorkspaceCoordinateTests::toShellClampsToBounds()
PASS   : WorkspaceCoordinateTests::toWorkspaceClampsToBounds()
PASS   : WorkspaceCoordinateTests::boundsAreConfigurable()
PASS   : WorkspaceCoordinateTests::hugeScaleSaturates()
PASS   : WorkspaceCoordinateTests::invalidConfigIsSanitised()
PASS   : WorkspaceCoordinateTests::cleanupTestCase()
Totals: 12 passed, 0 failed, 0 skipped, 0 blacklisted, 7ms
********* Finished testing of WorkspaceCoordinateTests *********
```

- Covered: round trip (100 %, 150 %), negative origin, 150 % scale, half-away-from-zero rounding, clamp in both directions, configurable bounds, int saturation, invalid-config sanitising.
- Not covered yet: T02+ (model, persistence), DPI other than 150 %, real desktop (not touched).

## M02 consolidation and T07 finish (2026-12-12)
- Consolidated T01-T07 onto `Claude/m02-continue-e8fa13` (cut from bb72693 = tip of `feat/occlusion-shuffle-native`): cherry-picks 43cd24b, 5dfa625, d76721a, ad74211, 0173ddb, 72b8119, fbcd67e. One conflict (scripts/tests/CMakeLists.txt, T04 vs T05 target blocks), resolved by keeping both blocks. Other branches untouched.
- Tests (Qt 6.12.1 mingw_64, GCC 15.1.0, Debug, Ninja, built in scratch dir): WorkspaceCoordinateTests 12/12, WorkspaceModelTests 19/19, WorkspacePersistenceTests 23/23, WorkspaceRecoveryTests 12/12, WorkspaceIdentityTests 25/25, WorkspaceReconcileTests 15/15, WorkspaceShellAdapterTests 18/18. Total 124 passed, 0 failed, 0 skipped.
- Note: test executables are WIN32 GUI binaries, so stdout is empty; use `-o <file>,txt`.
- T07 code: SettingsManager `workspace/enabled` (default false). CMake option `MOTIVA_ENABLE_WORKSPACE` (default OFF) adds the workspace sources and defines MOTIVA_ENABLE_WORKSPACE. `ShellWorker` (scripts/src/workspace/ShellWorker.cpp) is a QThread that calls CoInitializeEx(COINIT_APARTMENTTHREADED) before creating NativeDesktopPort; snapshot() is marshalled onto it. Read-only. No writes.
- Verification: `-Wall -Wextra` syntax check clean for ShellWorker.cpp, NativeDesktopPort.cpp, NativeIconPositionController.cpp, ExplorerLifecycleMonitor.cpp; SettingsManager.cpp syntax clean. Full Motiva link NOT RUN. ShellWorker runtime NOT RUN (would be a desktop read; not started without a call site).
- M02 spec has no T08 or T09 task definitions. Nothing was recorded for them. The DPI and second-monitor check (T09 in M01 numbering) remains NOT RUN, per PROGRESS.md.
- Real-desktop writes: none in this session (D-018).

## M02-T07 finish: runtime wiring and build check (2026-12-13)
- Branch `Claude/m02-t07-finish-wiring` cut from 4598160 (`Claude/m02-continue-e8fa13`). The worktree's prior branch had no M02 code.
- Wiring: `scripts/main/main.cpp` creates a `motiva::workspace::ShellWorker` only when `SettingsManager::workspaceEnabled()` is true, inside `#ifdef MOTIVA_ENABLE_WORKSPACE`. Default builds have no reference to it. Worker is stopped with `stopAndJoin()` after `app.exec()` returns. No `snapshot()`, `writePosition` or other shell call is made from main.cpp.
- Build (Qt 6.12.1 mingw_64, GCC 15.1.0, Ninja, Release, scratch dir `C:/Users/lenovo/AppData/Local/Temp/claude/m02build`, outside the repo):
  - ON: `cmake -S . -B <scratch>/on -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64 -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1510_64/bin/g++.exe -DCMAKE_BUILD_TYPE=Release -DMOTIVA_ENABLE_WORKSPACE=ON`, then `cmake --build . --target Motiva`. Result: exit 0, `[84/84] Linking CXX executable Motiva.exe`.
  - OFF: same with `-DMOTIVA_ENABLE_WORKSPACE=OFF`. Result: exit 0, `[73/73] Linking CXX executable Motiva.exe`.
  - Warnings from existing code (e.g. QtConcurrent `run` template) were printed; no errors. CMake warned that `third_party/rclone/rclone.exe` is missing (pre-existing, not a build failure).
- Suites: standalone project `scripts/tests` configured in scratch dir (`-DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64`), built, then run with `-o <file>,txt` and `PATH` including `C:/Qt/6.12.1/mingw_64/bin` (without it the executables exit 127, missing DLLs).
  - WorkspaceCoordinateTests 12 passed, WorkspaceModelTests 19, WorkspacePersistenceTests 23, WorkspaceRecoveryTests 12, WorkspaceIdentityTests 25, WorkspaceReconcileTests 15, WorkspaceShellAdapterTests 18. Total 124 passed, 0 failed, 0 skipped.
- Desktop: NOT RUN. The flagged worker has not been started on a real desktop. No read-only run and no write (D-018).
- Not verified: runtime behaviour of the wired worker on a machine with `workspace/enabled=true`; ON build is not a link-time test of the feature.
- M02 spec has no T08 or T09 task definitions. None were invented or recorded as done.

## M02 incomplete-items closure (2026-12-13)
- Fault-injection gaps listed as deferred to T07 are now covered by `WorkspaceShellAdapterTests`: shell not ready (`notReadyAbortsBatch`), E_ACCESSDENIED (`accessDeniedCountsAsFailure`), verify mismatch (`mismatchWithoutGridIsVerifyMismatch`, `unknownReadBackIsVerifyMismatch`), batch abort threshold (`threeFailuresAbortRestOfBatch`).
- Disk-full (previously partial): added `WorkspacePersistenceTests::unwritableTempReportsWriteErrorAndKeepsTarget`, which blocks the temp path with a directory and expects `TempWriteError` with the target unchanged. This is a real write-error path, not an injected fault. A genuine full-disk condition is still not simulated.
- Totals after this change: WorkspacePersistenceTests 24/24, all seven suites 125 passed, 0 failed.
- Still NOT RUN: real-desktop run with the flag on; DPI and second-monitor checks. No T08/T09 definitions exist in the spec.

## M02-T07 flagged desktop run (2026-12-13)
- Build: commit 9dc59b6 exported to scratch (outside repo), CMake Ninja, Qt 6.12.1 MinGW, GCC 15.1.0, `MOTIVA_ENABLE_WORKSPACE=ON`: `[84/84] Linking Motiva.exe`.
- Setup: closed the running Motiva (user approved); set `HKCU\Software\Motiva\Motiva\workspace\enabled` = `true` (was absent, default off); removed after the run, confirmed absent.
- Run: two launches, each about 40 s, no crash, process alive while observed. Scratch app closed; original Motiva not restarted.
- Result: worker start NOT CONFIRMED. `%TEMP%\Motiva.log` and captured stdout/stderr contain no `[Workspace]` or `ShellWorker` line (qInfo may not reach the file log). Code path requires `workspaceEnabled()` true, which reads the same registry key.
- Side effect seen in log: normal startup `RefreshDesktopBackground` re-applied Explorer's wallpaper. No worker write was made.
- Still NOT RUN: DPI and second-monitor checks (one monitor, 125 % scale, 1920x1080 native); real full-disk simulation.

## M02 full-disk test (2026-12-13)
- Method: elevated script `fulldisk-test.ps1` (scratch, outside repo) created an 8 MB NTFS virtual disk, mounted it as Z:, filled it with `fulldisk_harness.exe` (real write failure, no injected fault), ran `saveLayoutFile` on a 20,000-item snapshot, freed space, saved again, then detached and deleted the virtual disk. Real drives were not filled.
- Run 1: FAIL in the harness setup, not the save code. Leftover space (about 20 KB) fit a 200-item save, which returned Ok. Harness changed to a larger snapshot.
- Run 2 (final): `save_on_full=TempWriteError`, `target_unchanged=1`, `save_after_free=Ok`, `RESULT=PASS`, harness exit 0.
- Scope: `LayoutPersistence` write-error path on a real full volume. Not a full-app test under a full disk.
- Still NOT RUN: DPI and second-monitor checks.

## M02 DPI run at 150 % (2026-12-13)
- Display scale set by the user to 150 % (Windows Settings). Verified read-only: LOGPIXELSX 144 (150 %), single monitor, logical 1280x720 from 1920x1080 native.
- Flagged build (commit 9dc59b6, `MOTIVA_ENABLE_WORKSPACE=ON`) ran once, about 40 s, temporary `workspace/enabled=true`, then removed. Log line: `[Workspace] ShellWorker started (read-only)`. No crash. Scratch app closed.
- Note: the 125 % run (earlier) did not log that line; the cause is not established.
- Scope: one scale, one monitor. Still NOT RUN: 100 % scale, second monitor. Scale not yet restored to 125 %.

## M02 final regression run (2026-12-13)
- Commit 40abd3e, scratch build of `scripts/tests` (Qt 6.12.1 MinGW, GCC 15.1.0, Release). Seven workspace suites: 125 passed, 0 failed, 0 skipped (Coordinate 12, Model 19, Persistence 24, Recovery 12, Identity 25, Reconcile 15, ShellAdapter 18).
