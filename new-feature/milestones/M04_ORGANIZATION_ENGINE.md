# M04 — Organization engine

**Status (2026-12-26):** T01-T07 done; T08 done. Scenario 2 (region) closed as test-only by user decision (G4 fallback); live overlay check NOT VERIFIED (2026-12-25 and 2026-12-26 attempts, see EXPERIMENT_LOG). Scenarios 1, 3, 4 PASS; conflict observed only. G4 closed on fallback 2026-12-15: free placement only.

## Objective
Free positioning, visual region model, smart groups with atomic-as-possible group moves, optional
snapping, and conflict resolution — all computed in pure code, applied only through the single position
controller.

## Scope
- `SpatialRegionManager`, `SmartGroupManager`, `SnapEngine`, `IconSpatialLayoutEngine` (pure),
  `IconInteractionBridge` (observes native drags).
- Commands for: place item, move item, create/delete region, create/rename/delete group, add/remove
  member, move group, snap all (explicit).
- Region drawing data only (rectangles and labels to M05 interface).

## Out of scope
- Rendering regions (M05). Icon styling (not possible). Nested groups (Q-07 proposes no).

## Prerequisites
- M02 gate G2. M03 gate G3 for viewport-aware placement. User answers Q-07, O-ORG-1.

## Expected source files (new)
- `scripts/include/workspace/organization/*.h`, `scripts/src/workspace/organization/*.cpp`
- `scripts/tests/WorkspaceRegionTests.cpp`, `WorkspaceGroupTests.cpp`, `WorkspaceSnapTests.cpp`,
  `WorkspaceLayoutEngineTests.cpp`
- Edit: CMake lists only.

## Exact tasks
- [x] **T01 SnapEngine (pure).** Grid rounding, tolerance boundaries, neighbour alignment. Tests.
  - **Result (verified 2026-12-14):** `WorkspaceSnapTests` 37 passed, 0 failed, 0 skipped (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Text log via `-txt`, exit code 0.
  - Files: `scripts/include/workspace/organization/SnapEngine.h`, `scripts/src/workspace/organization/SnapEngine.cpp`, `scripts/tests/WorkspaceSnapTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Rule (inclusive): a difference equal to the tolerance snaps; tolerance + 1 does not. Negative tolerance acts as 0. Grid rounds to nearest multiple, ties toward +infinity; step <= 0 disables grid. Neighbour lines per axis: low edge, centre, high edge of each neighbour; nearest line within tolerance wins.
  - Status: unit tests only. Not in the main build (test-only, like T01 to T03 of M03).
- [x] **T02 IconSpatialLayoutEngine (pure).** Deterministic targets; spiral search max 64 steps; clamp to
  visible rectangle. Tests.
  - **Result (verified 2026-12-14):** `WorkspaceLayoutEngineTests` 20 passed, 0 failed, 0 skipped (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). Text log via `-txt`, exit code 0. Build clean, no warnings.
  - Files: `scripts/include/workspace/organization/IconSpatialLayoutEngine.h`, `scripts/src/workspace/organization/IconSpatialLayoutEngine.cpp`, `scripts/tests/WorkspaceLayoutEngineTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Rule: start cell = `SnapEngine::snap` (grid, then neighbour alignment against occupied points as 1x1 neighbours), clamped to visible bounds. Spiral steps 1..64 (right, down, left, up; leg lengths 1,1,2,2,3,3...), cell = gridStep (or 1). Free = no occupied point equal. Not found within 64 steps returns `found = false`, `steps = 64`, clamped start cell.
  - Status: unit tests only. Not in the main build (test-only, like T01).
- [x] **T03 SpatialRegionManager.** CRUD, overlap warning, limit 200. Tests.
  - **Result (verified 2026-12-14):** `WorkspaceRegionTests` 32 passed, 0 failed, 0 skipped (Qt 6.12.1, mingw1510 GCC 15.1.0, Release). QTest text log via `-txt`, exit code 0. Build clean, no warnings.
  - Files: `scripts/include/workspace/organization/SpatialRegionManager.h`, `scripts/src/workspace/organization/SpatialRegionManager.cpp`, `scripts/tests/WorkspaceRegionTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Rule (half-open): a region covers x in [minX, maxX), y in [minY, maxY); width and height must be > 0. Overlap = open interiors intersect, so touching edges do not overlap. Create, move and resize succeed and return the overlapping ids as a warning. Limit: `kMaxRegions` = 200; the 201st create returns `LimitReached` and stores nothing. Unknown id on move, resize or remove returns `UnknownId` and changes nothing. Ids start at 1 and are never reused.
  - Status: unit tests only. Not in the main build (test-only, like T01 and T02).
- [x] **T04 SmartGroupManager.** Membership (one group per item), anchor + offsets, partial state. Tests.
  - **Result (verified 2026-12-14):** `WorkspaceGroupTests` 20 passed, 0 failed, 0 skipped (18 test functions plus initTestCase and cleanupTestCase; Qt 6.12.1, mingw1510 GCC 15.1.0, Release). QTest text log via `-o <file>,txt`, exit code 0. Build clean, no warnings with -Wall -Wextra.
  - Files: `scripts/include/workspace/organization/SmartGroupManager.h`, `scripts/src/workspace/organization/SmartGroupManager.cpp`, `scripts/tests/WorkspaceGroupTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Rule: one group per item (`ItemAlreadyGrouped` on a second add, nothing changes). Item id type is `ItemId` from `WorkspaceModel.h`; id 0 is `InvalidItem`. Anchor is a member with offset (0, 0); the first member becomes anchor. `setAnchor` and removing the anchor re-base offsets so members keep their absolute positions. `deleteGroup` releases all members. `resolve(group, anchorPosition, isKnown)` returns every member; unknown ones are `present = false` and listed in `missing` (partial state, never dropped). Positions are not clamped. Unknown group or member ids return `UnknownGroup` / `UnknownMember` and change nothing.
  - Status: unit tests only. Not in the main build (test-only, like T01 to T03).
- [x] **T05 Group move command.** Builds one `PositionBatch`; partial-failure marking. Test with fake controller.
  - **Result (verified 2026-12-14):** `WorkspaceGroupMoveTests` 17 passed, 0 failed, 0 skipped (15 test functions plus initTestCase and cleanupTestCase; Qt 6.12.1, mingw1510 GCC 15.1.0, Release). QTest text log via `-o <file>,txt`, exit code 0. Unit tests only, not in the main build.
  - Files: `scripts/include/workspace/organization/GroupMoveCommand.h`, `scripts/src/workspace/organization/GroupMoveCommand.cpp`, `scripts/tests/WorkspaceGroupMoveTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Batch type: the repo has no `PositionBatch` type. The batch is `std::vector<ReconcileWrite>`, the type `NativeIconPositionController::apply` takes, and results are `std::vector<WriteResult>`. The write path is the `IPositionWriter` interface; tests use a fake. `NativeIconPositionController` is not yet adapted to `IPositionWriter` (not wired, no production call site).
  - Rule: targets = anchor target + member offset (workspace units), converted by `CoordinateEngine::toShell`. Each member gets exactly one outcome: Placed (Ok or GridSnapped), Failed (out of bounds, not clamped; no key; no writer result; other WriteOutcome), or Missing (unknown to the workspace). `partial()` is true when any member is not Placed. Unknown group: no write. Revert re-sends the pre-move shell positions of every member that was sent.
  - Status: unit tests only. Not in the main build (test-only, like T01 to T04).
- [x] **T06 Conflict resolution rules.** Implement DATA/ORGANIZATION §6 table. Tests per row.
  - **Result (verified 2026-12-14):** `WorkspaceConflictTests` 18 passed, 0 failed, 5 skipped, 0 blacklisted (Qt 6.12.1, mingw1510 GCC 15.1.0, Release; QTest text log via `-o <file>,txt`, exit code 0). Build clean, no warnings. Unit tests only, not in the main build.
  - Files: `scripts/include/workspace/organization/ConflictResolver.h`, `scripts/src/workspace/organization/ConflictResolver.cpp`, `scripts/tests/WorkspaceConflictTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Table rows (ORGANIZATION_ENGINE.md §6, data rows counted from the top):
    - Row 1, same cell: implemented when exactly one claim is verified. The verified item keeps the cell; the other goes to the nearest free cell via `IconSpatialLayoutEngine::place` (64 steps), or `Unplaceable`. Tests: 3 data rows (`row1_sameCell`) and `row1_noFreeCellIsUnplaceable`.
    - Row 2, outside visible: clamp to the visible rectangle (`Clamped`), inside stays `Unchanged`, invalid bounds give `Undecided` (guard, not a table rule). Tests: 5 data rows and `row2_invalidVisibleBoundsIsUndecided`.
    - Row 3, deleted from shell: `MarkedMissing`, never pruned. Tests: 2 data rows.
    - Row 4, renamed: **not implemented**. Test skipped (`row4_renamedItem`).
    - Row 5, duplicate key: keep first, report later indices for the caller to log. Tests: 4 data rows.
  - Rows missing from the table (not implemented, tests skipped): item on a region boundary; group member outside bounds (T05 already marks it `Failed`, but there is no table row); placement overlapping a region (§3 says warn, no §6 row).
  - Open questions (T06):
    - O-T06-1: Row 1 when both or neither claim is verified. The table does not say who wins. Test `row1_bothOrNeitherVerifiedIsUndecided` skipped. Resolver returns `Undecided` and writes nothing.
    - O-T06-2: Row 4 rename. "Auto-match only when unambiguous; otherwise ask" needs a settled match signal (DATA_MODEL §Identity has a candidate rule, and O-ID-2 is open) and a pure form for "ask". Test `row4_renamedItem` skipped.
    - O-T06-3: Item placed on a region boundary. No row. Test `missing_itemOnRegionBoundary` skipped.
    - O-T06-4: Group member outside bounds. No row (T05 reports it as `Failed`). Test `missing_groupMemberOutsideBounds` skipped.
    - O-T06-5: Placement overlapping a region. §3 says warn, §6 has no row. Test `missing_placementOverlapsRegion` skipped.
  - Status: unit tests only. Not in the main build (test-only, like T01 to T05).
- [x] **T07 IconInteractionBridge.** Converts reconciler-observed positions into `placed` updates; never
  writes. Tests with snapshots.
  - **Result (verified 2026-12-14):** `WorkspaceInteractionTests` 11 passed, 0 failed, 0 skipped, 0 blacklisted, 8 ms (Qt 6.12.1, mingw1510 GCC 15.1.0, Release; QTest text log via `-o <file>,txt`, exit code 0). Counts 11 = 9 test functions + initTestCase + cleanupTestCase. Build clean, no warnings. **Unit tests only, not in the main build.**
  - Files: `scripts/include/workspace/organization/IconInteractionBridge.h`, `scripts/src/workspace/organization/IconInteractionBridge.cpp`, `scripts/tests/WorkspaceInteractionTests.cpp`; registered in `scripts/tests/CMakeLists.txt`.
  - Input: `ShellItemSnapshot` from `ShellStateReconciler.h` (reused, not new). Output: `PlacedUpdate` (id + clamped workspace position) and `UnknownObservation` (reported, never added).
  - Rules: reference = last observed shell position per key; first sighting compares with the model's own position. `placed` only when the position changed and the converted workspace position differs from the model. Model items only; unknown keys reported once per sighting or change. Empty key, unknown position, and duplicate keys are counted and skipped.
  - Tests: moved item gives one update (`movedKnownItemOneUpdate`); unchanged gives none (`unchangedItemNoUpdate`); unknown reported, not added (`unknownItemReportedNotAdded`); zero write calls via a counting `IShellPort` fake (`bridgeNeverCallsWriteInterface`). Also: move back to model position, missing item kept, clamp, skip counts, reset.
  - Caveat: the bridge takes snapshots, not a port, so the zero-writes test proves the snapshot feed path makes no writes; the bridge has no write dependency at all by construction.
- [x] **T08 Live tests (I2).** Free move, region create, group move of 3 test shortcuts, conflict case.
  Test shortcuts only; user approval.
  - **Result (run 2026-12-14, Windows 11, desktop folder `C:\Users\lenovo\OneDrive\Desktop`):**
    - Scenario 1, free move: **PASS.** `MotivaT08-test-A` moved from (17,734) to (1537,490) via `LVM_SETITEMPOSITION`; re-read confirmed.
    - Scenario 2, region create over test-shortcut area: **NOT VERIFIED; closed as test-only (user decision 2026-12-26).** Live attempts 2026-12-25 and 2026-12-26: no `[Ambient]` log line, no visible overlay; icons unchanged. `SpatialRegionManager` has no desktop write path; its only production consumer is `AmbientSceneEngine` (wallpaper overlay drawing, no icon moves), so there is no icon position to observe. Region data was not exercised live. 2026-12-26 Option A re-run: NOT RUN, blocked at step 1 (no production on/off path; the gate `workspace/ambientEnabled` has no caller, and regions come only from the test seed). See EXPERIMENT_LOG. Later the same day: real run with `out\build-ws\Motiva.exe` (workspace ON) — NOT OBSERVED (no overlay in the region rect; keys and wallpaper restored). Scenario 2 stays NOT VERIFIED. 2026-12-27 rerun on `out\build-ws\Motiva.exe` with the still PNG confirmed active by Motiva's own log (`Wallpaper Active`) and the ambient flags set: NOT OBSERVED (no overlay in the region rect; see EXPERIMENT_LOG 2026-12-27).
    - Scenario 3, group move of 3: **PASS.** `B`, `C`, `D` moved as a block to x=1537 (y 124, 246, 368); re-read confirmed all three.
    - Scenario 4, conflict (two test shortcuts on one cell): **PASS as observation only, not a T06 verification.** `D` was sent onto `B`'s cell (1537,124). Explorer did not keep both claims: `D` ended at (1537,246) and `C` was shifted from 246 to 368. No item was lost and no cell was shared at the end. Explorer's own rule differs from the T06 row 1 rule; this run does not verify T06.
  - **Explorer side effects:** the moves above were the only changes made by this run. No other item moved.
  - **Baseline (24 items, read-only, before any change):** This PC 17,2; Recycle Bin 17,124; Network 17,246; Control Panel 17,368; Wondershare Filmora 16 17,490; Blender 5.3 17,612; Demo.mp4 17,856; Dashboard.resora 397,856; dashboard 682,2; images.jpg 682,734; Python course 777,2; AI-Learning 872,2; chatbot 967,2; Collage 1062,2; WORK 1157,2; Unwanted 1252,2; ROADMAP.txt 1632,856; ANIME.xlsx 1727,2; SILENT_AUCTION.cpp 1727,368; verification.txt 1727,856; 100-Daysofcode.xlsx 1822,2; cheat_code_prompts.docx 1822,246; spec.md 1822,368; COLLAGE_REQIREMENTS.txt 1822,856.
  - **Cleanup:** the four files `MotivaT08-test-A/B/C/D.lnk` were deleted by exact name; `Test-Path` was false for each. After the delete, the desktop ListView kept four stale entries for those files (Explorer had not dropped them). A shell update notification did not clear them. A standard desktop refresh command (FCIDM_REFRESH) cleared them.
  - **Final list:** matches the baseline exactly (no differences in names or positions). No `MotivaT08` entries remain. Nothing was pushed.

## Expected results / acceptance
- All pure tests green. Group move with one failing member yields `partial` and no silent loss (test).
- I2 recorded for each scenario.

## Test cases
Table-driven for snapping and conflict rules; property-style random placement (no overlapping targets
after resolution, deterministic seed).

## Technical risks
- Group partial failures (R-05). Snapping vs. user free placement disagreement (ORG §5).
- Performance with 5 000 items (benchmark required before release).

## Definition of done
- All tasks recorded; ORGANIZATION_ENGINE.md updated with final rules; DECISIONS D-015 settled.

## Recovery / rollback
- Groups and regions are metadata: delete them to restore free layout. Group move can be reverted by
  restoring the pre-move positions held in the batch record (kept until next successful reconcile).

## Component dependencies
Organization → WorkspaceStateManager (M02), IconSpatialLayoutEngine → SnapEngine. Controller (M02) for writes.

## Dependencies on subsequent milestones
M05 draws regions from `SpatialRegionManager` data. M06 performance tests use group moves.

**2026-12-31:** O-T06-1 to 5 are decided (D-020) and implemented; `WorkspaceConflictTests` has no skips. Earlier text listing them as open is superseded. The NTFS file ID is not wired into the app.
