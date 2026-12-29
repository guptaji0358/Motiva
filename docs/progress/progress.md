# Motiva — Project Progress

- **Review ID:** `rev-20261229-201500`
- **Reviewed At:** `2026-12-29T20:15:00+05:30`
- **Scope:** Full-project scope: Core Motiva desktop app, playlists/library, Explorer shell, browser extension, cloud storage (rclone), website, Living Workspace (M01-M06), deferred validation (D1-D6), and local/remote Git branches.
- **Dashboard:** [progress.html](./progress.html)

## Summary Statistics

| Metric | Value |
| :--- | :--- |
| **Total Tasks** | 30 |
| **Completed (Verified)** | 19 (63.3%) |
| **Needs Verification** | 2 (6.7%) |
| **Remaining** | 9 (30.0%) |
| **Calculation Method** | `equal` |

## Completed

- [x] **TASK-001: Native Win32 & DirectComposition wallpaper attachment** — Verified in documented desktop runs and compiled cleanly in Motiva target. (`scripts/src/WindowsDesktopWallpaper.cpp`; `scripts/src/D3DWallpaperRenderer.cpp`; `README.md`)
- [x] **TASK-002: Video, GIF, still image & Binary Rain playback engine** — BinaryRainTests.exe, VideoPlayerRainTests.exe, and DesktopScalingTests.exe all exited 0 in an earlier review. (`scripts/src/VideoPlayer.cpp`; `scripts/tests/BinaryRainTests.cpp`; `scripts/tests/VideoPlayerRainTests.cpp`; `scripts/tests/DesktopScalingTests.cpp`)
- [x] **TASK-003: Virtual Desktop preview & multi-display surface model** — VdDesktopTests.exe exited 0 in an earlier review (VdWindowTests.exe compiled cleanly; skipped offscreen). (`scripts/src/VirtualDesktopWindow.cpp`; `scripts/tests/VdDesktopTests.cpp`)
- [x] **TASK-004: Desktop occlusion monitor & pause/resume policy** — OcclusionTests.exe compiled cleanly in an earlier review; single-monitor validation documented in readiness reports. (`scripts/src/OcclusionMonitor.cpp`; `INCOMPLETE-TESTS-BY-BUDGET.md`)
- [x] **TASK-005: GL-drawn UI toolkit, themes, & settings dialogs** — GlDropdownTests.exe exited 0 in an earlier review; dropdown popup fix committed at 008d325. (`scripts/src/GlUi.cpp`; `scripts/tests/GlDropdownTests.cpp`)
- [x] **TASK-007: SQLite playlist library, categories, shuffle rotation & Flow** — PlaylistShuffleTests.exe exited 0 in an earlier review. (`scripts/src/PlaylistLibrary.cpp`; `scripts/tests/PlaylistShuffleTests.cpp`)
- [x] **TASK-008: Local media backup, SHA-256 verification & media recovery** — BackupHashTests.exe exited 0 in an earlier review. (`scripts/src/LocalBackupProvider.cpp`; `scripts/tests/BackupHashTests.cpp`)
- [x] **TASK-009: Windows Explorer IExplorerCommand shell menu** — Implemented in MotivaShell.cpp and wired in CMakeLists.txt (additional polish on fix/cache-shell-website-polish). (`scripts/shell/MotivaShell.cpp`; `CMakeLists.txt`)
- [x] **TASK-010: Browser extension & Native Messaging host** — WebMediaNameTests.exe exited 0 and node filename.test.js passed 7/7 in an earlier review. (`scripts/extension/manifest.json`; `scripts/tests/WebMediaNameTests.cpp`; `scripts/extension/tests/filename.test.js`)
- [x] **Verified: TASK-012: Installer & clean deployment pipeline** — Run fresh deploy + Inno Setup build from integrated branch and verify clean installation on a second Windows PC. Evidence (2026-12-28): installer built from commit f11d809, SHA-256 42cb6b8a1ff2e931f8aa380a9342596738617c14aceb129f7f866fd860ad586e, unsigned. Clean install verified in a fresh VirtualBox Windows 11 Enterprise Evaluation VM (Motiva-Clean-Win11), used instead of a second physical PC. Silent install ran, and Motiva launched and stayed running. Not run: installer signing.
- [x] **TASK-013: Project showcase website** — Implemented in scripts/website/; note integrate/restore-website-svgs restores two SVGs dropped on Claude/m06-integration. (`scripts/website/index.html`)
- [x] **TASK-014: M01 Native icon PoC & Gate G1 decision** — PoC executed on 2026-12-12 and 2026-12-25; Gate G1 closed by user decision (D-011). (`new-feature/PROGRESS.md`)
- [x] **TASK-015: M02 Spatial engine, persistence, recovery, identity & reconciler** — WorkspaceCoordinateTests, WorkspaceModelTests, WorkspacePersistenceTests, WorkspaceRecoveryTests, WorkspaceIdentityTests, WorkspaceReconcileTests, and WorkspaceShellAdapterTests all exited 0. (`scripts/src/workspace/WorkspaceModel.cpp`; `scripts/tests/WorkspaceCoordinateTests.cpp`)
- [x] **TASK-017: M03 Viewport camera, topology manager & mode controllers** — WorkspaceViewportTests, WorkspaceTopologyTests, WorkspaceViewportRecordsTests, WorkspaceModeTests, WorkspaceConnectedTests, and WorkspaceIndependentTests all exited 0. (`scripts/src/workspace/viewport/MonitorViewportManager.cpp`; `scripts/tests/WorkspaceViewportTests.cpp`)
- [x] **TASK-019: M04 Organization engines & interaction bridge** — WorkspaceSnapTests, WorkspaceLayoutEngineTests, WorkspaceRegionTests, WorkspaceGroupTests, WorkspaceGroupMoveTests, WorkspaceConflictTests, and WorkspaceInteractionTests all exited 0. (`scripts/src/workspace/organization/SnapEngine.cpp`; `scripts/tests/WorkspaceSnapTests.cpp`)
- [x] **TASK-021: M05-T01..T04 Ambient scene engine, sink, overlay & coordinator** — WorkspaceAmbientTests, WorkspaceAmbientSinkTests, WorkspaceAmbientOverlayTests, and WorkspaceVisualCoordinatorTests all exited 0. (`scripts/src/WallpaperManager.cpp`; `scripts/tests/WorkspaceAmbientTests.cpp`)
- [x] **TASK-024: M06-T02 Corruption & fault-injection drill** — File-level drill 59/59 PASS and WorkspaceRecoveryTests.exe exited 0 in an earlier review. (`new-feature/milestones/M06_RELIABILITY_AND_RELEASE.md`; `scripts/tests/WorkspaceRecoveryTests.cpp`)

## Remaining Tasks

### Living Workspace — M03 & M04

- [ ] **TASK-018: M03-T07 Monitor unplug/primary swap drill & ViewportInputController** — Live multi-monitor unplug and primary display swap verification (M03-T07), plus ViewportInputController (tray/keyboard).
- [ ] **TASK-020: M04-T06 open conflict rules & M04-T08 scenario 2 region live check** — Resolve open conflict rules (O-T06-1 to 5, skipped rows in WorkspaceConflictTests) and verify live region outline rendering (M04-T08 scenario 2, NOT OBSERVED at ad5f822).

### Living Workspace — M05 & M06

- [ ] **TASK-022: M05-T05/T06 Live ambient regression, hit-test & video overlay** — Complete live desktop regression (T05 gate-off check), rubber-band/right-click hit-test verification (T06), and D-019 overlay-under-video decision.
- [ ] **TASK-023: M06-T01 Explorer restart soak (100x50)** — Survive 100 Explorer restarts with 50-item layout without position drift or non-test icon movement.
- [ ] **TASK-025: M06-T03 Scale, M06-T04 Topology & M06-T05 Upgrade drills** — Agree 500/5,000-item performance budgets (T03), run multi-monitor topology drill (T04), and integrate M06-T05 pre-migration backup fixes from Claude/m06-t07-release-41304c.
- [ ] **TASK-026: M06-T06 Compatibility matrix & M06-T07 Release readiness (Gate G6)** — Complete Windows build compatibility matrix (Q-08) and unblock Gate G6 release readiness.

### Deferred Validation & Branch Integration

- [ ] **TASK-027: D1 Physical multi-monitor validation (S01-S10)** — Run 10-scenario multi-monitor occlusion and sync validation harness (mm_validate.py) with a second physical display (R1).
- [ ] **TASK-028: D2 Independent-machine test of shipped build** — Test portable benchmark bundle and fresh MotivaSetup.exe installer on a second Windows PC (R2) with a different GPU vendor.
- [ ] **TASK-030: Branch integration** — Merge into main: feat/occlusion-shuffle-native (52 ahead, 23 behind origin/main), fix/cache-shell-website-polish (2 ahead), integrate/restore-website-svgs (1 ahead) and Claude/m06-t07-release-41304c (4 ahead).

## Needs Verification

- [ ] **Blocked: TASK-006: Performance intelligence & opt-in telemetry pipeline** — Still blocked on owner infrastructure: kProductionPublicKeyHex and kProductionEndpoint are empty (scripts/include/PerfProfile.h), so sync accepts only loopback endpoints. Client-side hardening committed in 1df9fd0; PerfIntelligenceTests 100 passed, 0 failed on 2026-12-29. Live loopback run of the real app on 2026-12-29 passed (upload, signed profile activated and confirmed, conditional re-fetch). Not tried against a real server. Supply a production ECDSA P-256 public key and https endpoint (private key kept outside the repo) and server-side privacy terms, then run a live end-to-end check.
- [ ] **Partially verified: TASK-011: Cloud storage read-only browsing via rclone** — Evidence (2026-12-28): Google Drive sign-in, folder listing and small download work. OneDrive and Dropbox are not verified. Google grants full Drive scope instead of the read-only scope requested; cause not found. Client secrets pasted in chat must be rotated.
- [x] **Verified: TASK-016: M02 Desktop ShellWorker check at 100% DPI & multi-monitor** — Run flagged Motiva build with workspace/enabled=true at 100% DPI and on a multi-monitor setup. Evidence (2026-12-27, scratch run 22:39:19): `[Workspace] ShellWorker started (read-only)` logged at 100% scale with two monitors. Motiva must be started again manually.
- [x] **Verified: TASK-029: Real-desktop GUI & occlusion unit suites (VdWindowTests, OcclusionTests)** — Execute VdWindowTests.exe and OcclusionTests.exe in an interactive Windows desktop session. Evidence (2026-12-27, Qt 6.12.1 mingw runtime, no offscreen): VdWindowTests 5 passed, 0 failed, 0 skipped; OcclusionTests 11 passed, 0 failed, 0 skipped.

## Task Dependencies

- **TASK-016** depends on **TASK-015** — Requires M02 ShellWorker and spatial engine
- **TASK-018** depends on **TASK-017** — Builds on M03 viewport topology and mode controllers
- **TASK-020** depends on **TASK-019** — Extends M04 conflict resolver and region manager
- **TASK-022** depends on **TASK-021** — Tests the M05 ambient rendering pipeline live
- **TASK-026** depends on **TASK-023** — Gate G6 waits on M06-T01 soak resolution
- **TASK-026** depends on **TASK-025** — Gate G6 waits on M06-T03/T04/T05
- **TASK-028** depends on **TASK-012** — Requires fresh MotivaSetup.exe deployment

## Branch Breakdown

- **`feat/occlusion-shuffle-native`** (local, `3bbb0a9`): 19/30 completed (63.3%), 2 needs verification, 9 remaining
- **`origin/main`** (remote, `9adafa3`): 1/2 completed (50.0%), 0 needs verification, 1 remaining
- **`main`** (local, `9adafa3`): 0/1 completed (0.0%), 0 needs verification, 1 remaining
- **`fix/cache-shell-website-polish`** (local, `49f1ef9`): 0/1 completed (0.0%), 1 needs verification, 0 remaining
- **`integrate/restore-website-svgs`** (local, `c49dd93`): 0/1 completed (0.0%), 1 needs verification, 0 remaining
- **`Claude/m06-t07-release-41304c`** (local, `7a6c1e3`): 0/1 completed (0.0%), 1 needs verification, 0 remaining

## This review (2026-12-29)

- Dashboard choices reused from the previous review: detailed, equal weighting, latest review only.
- Fetched all remotes. Ran on 3bbb0a9: PerfIntelligenceTests 100/100, OcclusionTests 11/11, WebMediaName, BinaryRain, DesktopScaling, VdDesktop and all Workspace suites that started had 0 failures (WorkspaceConflictTests 5 skipped); extension tests 52/52.
- VideoPlayerRainTests passed 26/26 earlier on 2026-12-29, before Qt was removed.
- Qt disappeared from D:\Library\Qt6 at about 20:09 during the test run; GlDropdown, PlaylistShuffle, StillOverlay, VdWindow, VideoPlayerRain and WorkspaceAmbientOverlay suites did not start in that run. Their earlier results stand but were not repeated.
- Multi-monitor (M03-T07, M06-T04, D1) and second-PC (D2) tests cannot run on this single-display laptop.
- Live cloud storage sign-in and desktop icon-write tests were not executed.
- Task list reconciled with branches and tests; requirements and source were not re-inspected task by task.
