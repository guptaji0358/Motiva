# Motiva — Project Progress

- **Review ID:** `rev-20270101-followups`
- **Reviewed At:** `2027-01-01T18:00:00+05:30`
- **Scope:** Full-project scope: Core Motiva desktop app, playlists/library, Explorer shell, browser extension, cloud storage (rclone), website, Living Workspace (M01-M06), deferred validation (D1-D6), and local/remote Git branches.
- **Dashboard:** [progress.html](./progress.html)

## Summary Statistics

| Metric | Value |
| :--- | :--- |
| **Total Tasks** | 33 |
| **Completed (Verified)** | 23 (69.7%) |
| **Needs Verification** | 5 (15.2%) |
| **Remaining** | 5 (15.2%) |
| **Calculation Method** | `equal` |

## Completed

- [x] **TASK-020: M04-T06 open conflict rules & M04-T08 scenario 2 region live check** — Conflict rules O-T06-1..5 and the live region outline check (M04-T08 scenario 2).
- [x] **TASK-023: M06-T01 Explorer restart soak (100x50)** — Survive 100 Explorer restarts with 50-item layout without position drift or non-test icon movement.
- [x] **TASK-001: Native Win32 & DirectComposition wallpaper attachment** — Verified in documented desktop runs and compiled cleanly in Motiva target. (`scripts/src/WindowsDesktopWallpaper.cpp`; `scripts/src/D3DWallpaperRenderer.cpp`; `README.md`)
- [x] **TASK-002: Video, GIF, still image & Binary Rain playback engine** — BinaryRainTests.exe, VideoPlayerRainTests.exe, and DesktopScalingTests.exe all exited 0 in an earlier review. (`scripts/src/VideoPlayer.cpp`; `scripts/tests/BinaryRainTests.cpp`; `scripts/tests/VideoPlayerRainTests.cpp`; `scripts/tests/DesktopScalingTests.cpp`)
- [x] **TASK-003: Virtual Desktop preview & multi-display surface model** — VdDesktopTests.exe exited 0 in an earlier review (VdWindowTests.exe compiled cleanly; skipped offscreen). (`scripts/src/VirtualDesktopWindow.cpp`; `scripts/tests/VdDesktopTests.cpp`)
- [x] **TASK-004: Desktop occlusion monitor & pause/resume policy** — OcclusionTests.exe compiled cleanly in an earlier review; single-monitor validation documented in readiness reports. (`scripts/src/OcclusionMonitor.cpp`; `INCOMPLETE-TESTS-BY-BUDGET.md`)
- [x] **TASK-005: GL-drawn UI toolkit, themes, & settings dialogs** — GlDropdownTests.exe exited 0 in an earlier review; dropdown popup fix committed at 008d325. (`scripts/src/GlUi.cpp`; `scripts/tests/GlDropdownTests.cpp`)
- [x] **TASK-006: Performance intelligence & opt-in telemetry pipeline** — Verified live on 2026-12-30: the full app activated signed profile v1 from a Cloudflare Worker and confirmed it after a wallpaper apply. The live setup, production URL and key were then removed at the owner's request, so the shipped build does not sync.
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
- [x] **TASK-031: Finish the MSVC build migration** — Built, deployed, packaged and tested with MSVC on 2026-12-30; automations converted. MinGW not built. (`build-and-deploy.bat`; `.claude/lias`)

## Remaining Tasks

### Living Workspace — M03 & M04

- [ ] **TASK-018: M03-T07 Monitor unplug/primary swap drill** — Live monitor unplug and primary display swap verification (M03-T07). Needs a second monitor. ViewportInputController is out of scope for v1 (D-021).

### Living Workspace — M05 & M06

- [ ] **TASK-025: M06-T04 Topology drill (T03 and T05 done)** — T04 monitor add/remove/primary swap needs a second monitor. T03 budgets accepted (D-021); T05 upgrade drill done.
- [ ] **TASK-026: M06-T07 Release readiness (Gate G6)** — G6 stays blocked until the app re-applies positions after an Explorer restart and storage moves to SQLite (D-022); T04 hardware. S1 = 100x50, passed with finding. Regression green 2027-01-01 (40 suites, 800/0/0).

### Deferred Validation & Branch Integration

- [ ] **TASK-027: D1 Physical multi-monitor validation (S01-S10)** — Run 10-scenario multi-monitor occlusion and sync validation harness (mm_validate.py) with a second physical display (R1).
- [ ] **TASK-028: D2 Independent-machine test of shipped build** — Test portable benchmark bundle and fresh MotivaSetup.exe installer on a second Windows PC (R2) with a different GPU vendor.

### Build toolchain


## Needs Verification

- [ ] **TASK-032: Re-apply workspace positions after Explorer restart** — Implemented in 094d2b4 (not merged, not pushed). Reported by its session: restore tests 13/0, app builds with the option on and off; fake shell ports only. No app code writes positions yet, so it is inert and G6 stays blocked. To check: Merge; add a feature that writes positions through applyPositions(); live Explorer restart (needs approval); full suite.
- [ ] **TASK-033: Move workspace layout storage to SQLite** — Implemented in 6cffd98 and ea7b472 (not merged, not pushed). Reported by its session: persistence, recovery, corruption and upgrade-drill suites pass, app builds with the feature on. No app code calls save() yet. To check: Merge and run the full suite on the combined result.
- [ ] **TASK-030: Branch integration & dirty working-tree reconciliation** — integrate/remaining-tasks was merged into origin/main (PR #14, 978aded). Three later local commits are not pushed. Other local branches not merged into main were not reviewed.
- [ ] **TASK-022: M05-T05/T06 Live ambient regression, hit-test & video overlay** — 2026-12-31 live run: overlay shown with gate on (also after one Explorer restart), absent with gate off, icons unchanged, settings restored. NOT RUN: click, rubber-band, right-click and drag checks, detach, video, Binary Rain.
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

- **`feat/occlusion-shuffle-native`** (local, `fcc5aef`, merged into main): 21/31 completed (67.7%), 1 needs verification, 9 remaining
- **`origin/main`** (remote, `5adde87`): 2/2 completed (100.0%), 0 needs verification, 0 remaining
- **`main`** (local, `5adde87`): 1/1 completed (100.0%), 0 needs verification, 0 remaining
- **`fix/cache-shell-website-polish`** (local, `49f1ef9`): 0/1 completed (0.0%), 1 needs verification, 0 remaining
- **`integrate/restore-website-svgs`** (local, `c49dd93`): 0/1 completed (0.0%), 1 needs verification, 0 remaining
- **`Claude/m06-t07-release-41304c`** (local, `7a6c1e3`): 0/1 completed (0.0%), 1 needs verification, 0 remaining

## This review (2027-01-01, targeted)

- **TASK-018** (remaining): Live monitor unplug and primary display swap verification (M03-T07). Needs a second monitor. ViewportInputController is out of scope for v1 (D-021).
- **TASK-020** (completed): Conflict rules O-T06-1..5 implemented with passing tests (NTFS file ID not wired into the app). Region outline observed live on 2026-12-31 with a seeded test region.
- **TASK-023** (completed): 2026-12-31 full 100x50 live run: 100/100 recovered, 0 test items lost, 0 of 27 own icons moved. Finding: 50/50 positions drift on every forced restart and are recovered by re-apply. Passed with finding on the user's delegation. I3 (2027-01-01, 1x1): item survived, position drifted and was recovered, position not kept.
- **TASK-025** (remaining): T04 monitor add/remove/primary swap needs a second monitor. T03 budgets accepted (D-021); T05 upgrade drill done.
- **TASK-026** (remaining): G6 stays blocked until the app re-applies positions after an Explorer restart and storage moves to SQLite (D-022); T04 hardware. S1 = 100x50, passed with finding. Regression green 2027-01-01 (40 suites, 800/0/0).
- **TASK-030** (needs_verification): integrate/remaining-tasks was merged into origin/main (PR #14, 978aded). Three later local commits are not pushed. Other local branches not merged into main were not reviewed.

## Follow-up sessions (2027-01-01)

- **TASK-032** (needs_verification): Implemented in 094d2b4 (not merged, not pushed). Reported by its session: restore tests 13/0, app builds with the option on and off; fake shell ports only. No app code writes positions yet, so it is inert and G6 stays blocked.
- **TASK-033** (needs_verification): Implemented in 6cffd98 and ea7b472 (not merged, not pushed). Reported by its session: persistence, recovery, corruption and upgrade-drill suites pass, app builds with the feature on. No app code calls save() yet.
