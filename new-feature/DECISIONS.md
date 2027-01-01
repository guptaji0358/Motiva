# Decision log

Format: ID · status · decision · reason · evidence.

## D-001 · accepted · Native icons remain Explorer-owned; no duplicate or fake icons
Reason: product principle (brief §Final Engineering Principle; PRODUCT_VISION). Evidence: brief.

## D-002 · accepted · Single writer for shell positions
`NativeIconPositionController` is the only code that writes positions. Reason: auditability, retries,
verification. Evidence: ARCHITECTURE §3, CONTRACTS.

## D-003 · accepted · Use `IFolderView::SelectAndPositionItems` as the primary mechanism
Reason: documented supported interface; Raymond Chen describes it as the supported route.
Evidence: TECHNICAL_RESEARCH §2.1 (Microsoft Learn + devblogs). Not yet proven in this repo (M01).

## D-004 · accepted · Direct ListView writes are rejected
Reason: unsupported; broke after 1809. Diagnostic reads are allowed. Evidence: TECH §2.3.

## D-005 · accepted · Reuse the existing wallpaper pipeline for the ambient layer
Reason: DComp renderer, attach, and verification are proven in the repo. Evidence:
`.claude/memory/decisions.md` (Desktop attach).

## D-006 · accepted · Do not promote the Virtual Desktop Preview fake icons into the feature
Reason: preview is a simulation; fake icons violate the product rule. Evidence: `modules.md`
(Virtual Desktop Preview), brief.

## D-007 · accepted · Pure engines separated from platform code
Reason: testability and no COM in logic. Evidence: ARCHITECTURE §4.

## D-008 · accepted · Auto-arrange and align-to-grid are never changed without consent
Reason: changing user shell settings is outside the feature's remit. Evidence: WINDOWS §4.

## D-009 · accepted · Default: never auto-apply a saved layout on startup (until G6)
Reason: avoids surprise rearrangement; mirrors the existing "no auto-reattach on cold start" decision
(`.claude/memory/decisions.md`, status-log-05).

## D-010 · accepted · Layout is stored in a SQLite database (user decision, 2026-12-23)
Supersedes the earlier proposal "layout in a JSON file, not in `.mtv`" (proposed 2026-12-12, withdrawn).
Consequences: no standalone JSON file is the primary layout store. Open, not decided here: whether the
layout lives in the existing `.mtv` library database or a separate SQLite file, and the table schema.
Both must be settled from the existing database code (`scripts/src/LibraryDatabase.cpp`, `.mtv` schema
migrations up to v9) before M02-T05. The JSON-file design in DATA_MODEL.md and PERSISTENCE_AND_RECOVERY.md
is superseded and needs rewriting.
Implemented 2027-01-01 (TASK-033): a separate SQLite file `workspace-layout.db`, not the `.mtv` library;
schema and reasons in DATA_MODEL.md.

## D-011 · accepted · Bounded workspace is the v1 baseline (answered 2026-12-12)
Reason: documented API covers visible items only (L-01); M01 showed off-screen positions are not retained across an Explorer restart (T07, poc log). Accepted by the user as an implementation decision (Q-05), not a change to PRODUCT_VISION.
Consequences: the coordinate engine keeps workspace bounds configurable so larger workspaces can be added later without a model change; positions are clamped to the bounds (R-11). Independent and connected viewport modes stay as planned (D-012, D-013), limited to what Windows Shell integration supports.
Evidence: research/EXPERIMENT_LOG.md (M01 T05–T07); research/logs/poc-2026-12-12-T07-*.log.

## D-012 · accepted · Independent viewports apply to the ambient layer and Motiva overlays; native icons share one layout (user decision, 2026-12-23)
Reason: one shell desktop view (L-02). Answers Q-04 (answered yes on 2026-12-15, see PROGRESS.md; this
entry records the acceptance). Native icons use one shared layout; each monitor gets its own ambient background.
Evidence: PROGRESS.md "Gate decisions by user"; G3 closed on this basis.

## D-013 · accepted · Hybrid is a switch between the D-012 architecture and connected behaviour; it is NOT a third independent layout (user decision, 2026-12-23)
Reason: keeps one icon layout and one write path. Preserve this distinction in architecture docs.

## D-014 · accepted · Identity = hash of normalized parsing name + item type; renames handled through candidate matching (user decision, 2026-12-23)
Reason: display names are not unique (DATA_MODEL §Identity).
Still open (implementation level, not decided by this entry): O-ID-1 (shell display name stability,
WINDOWS_SHELL_INTEGRATION) and O-ID-2 (whether to add the NTFS file ID as a second match signal).
No candidate-matching algorithm or rename-detection guarantee is established by this entry; it needs
implementation evidence.

## D-015 · accepted · A shell item belongs to at most one smart group in v1 (user decision, 2026-12-23)
Reason: simpler conflict rules. Answers Q-07. Not extended to later versions unless stated.

## D-016 · accepted · Feature remains OFF by default until G6 (user decision, 2026-12-23)
Reason: reliability first (brief §6). Opt-in behaviour is kept until G6 is satisfied (see G6 entry below).
Evidence of the default in source: see M06 T07 status (CMakeLists option OFF; `workspace/enabled` default false).

## D-017 · accepted · Unknown shell items stay where Windows placed them unless the user enables "place new items" (user decision, 2026-12-23)
Reason: never reposition content the user did not ask Motiva to manage. Motiva may place new items only
when the user explicitly enables that setting; with it disabled, Windows placement is preserved.
Implementation of the setting is not verified in this entry.

## Q-06 · accepted · Motiva never changes Windows Auto arrange or Align to grid without explicit user consent (user decision, 2026-12-23)
Reason: general feature activation is not consent. Consistent with D-008. Answers Q-06 in RISKS_AND_LIMITATIONS.md.

## G6 · confirmed policy · Release gate BLOCKED until all blockers are resolved (user decision, 2026-12-23)
G6 is not satisfied. The feature stays opt-in (D-016) until G6 is genuinely met. Current blockers and their
evidence are listed in RISKS_AND_LIMITATIONS.md ("G6 blockers"). Do not mark G6 complete while any remains.

## D-018 · accepted · Experiments that touch the real desktop need explicit user approval
Reason: brief §10 and reliability rules; a broken desktop is a user-visible failure.
User approvals recorded 2026-12-23 (approval to execute only; none of these tests has been executed under
this approval, and no result is recorded for it):
- M06-T01 Explorer restart soak: APPROVED.
- M06-T03 hardware test: APPROVED.
- M06-T04 hardware test: APPROVED.
Earlier run: M06-T01 was executed on 2026-12-16 under a separate approval (research/m06-t01-soak.md).
Restrictions: no blanket approval for other live desktop operations.

## D-019 · accepted · Ambient overlay is a CPU-composed still frame, not a second DComp visual (M05-T03)
Reason: the renderer hook must be additive and default-off, and it must reuse the one presentation path
that already handles uploads, Present, crossfade, attach verification and `presentLastFrame()`. A DComp
overlay would need a second swap chain or visual plus a shader change in the live wallpaper path. The
overlay is therefore rasterized once per scene change (`workspace/ambient/AmbientOverlayCanvas.h`,
Format_RGB32, surface-sized) and presented through `presentFrame()` as a tagged still when no video frame
has been shown. It is never rebuilt per video frame.
Measured (CPU only, this machine, Qt 6.12.1 mingw1510, Release, `WorkspaceAmbientOverlayTests`
`measureCanvasBuildCpu`, 50 regions with labels, median of 15 runs):
- 1920x1080: median 2255 us (min 2143, max 2841)
- 3840x2160: median 7527 us (min 6826, max 8356)
Not measured: the DComp alternative. It needs a live D3D11/DComp target on a real desktop, which is not
approved for this task (T05). The choice rests on the structural argument above plus this CPU cost. Revisit
it if the overlay has to sit under video frames.
Limitation (open): the overlay is NOT drawn under video frames in this version. With a video frame shown,
the overlay is stored and not visible. Milestone wording "drawn before any existing video frame" is therefore
only partly met. Compositing under video needs a decision at T04/T05 approval.
Consequences: a scene change that happens while video is not showing crossfades (650 ms, existing still
path) and is not repeated per frame. Panning a scene many times per second would cause many crossfades. T04
must rate-limit scene pushes. Labels use the default QFont (font choice still open in M05).
Evidence: new-feature/milestones/M05_AMBIENT_RENDERING.md (M05 T03); scripts/tests/WorkspaceAmbientOverlayTests.cpp.
User decision (2026-12-25): option A accepted. The overlay stays hidden under video frames; the limitation is documented. Option C (GPU alpha-blend in the presentation path, roughly 80–150 lines plus a shader change) was NOT chosen. Option B (CPU blend in the playback path) is rejected. Recorded from the M05 coordinator-session report; the change is local to that session's branch until merged.

## D-020 · accepted · Conflict resolver open rules O-T06-1 to 5 (user decision, 2026-12-31)
- O-T06-1: two items on one cell: both verified, move nothing and report; neither verified, lower item ID keeps it.
- O-T06-2: a rename is auto-matched only by NTFS file ID; otherwise the old item stays missing and is reported.
- O-T06-3: region boundaries are half-open (left and top edges are inside).
- O-T06-4: a group member that would land outside bounds fails and the group is marked partial.
- O-T06-5: a placement overlapping a region is allowed with a warning; nothing is moved for it.

## D-021 · accepted · v1 release positions (user decision, 2026-12-31)
- The tray/keyboard ViewportInputController is out of scope for v1.
- M06-T03 budgets (recorded targets, not automated gates): 500 items: read 250 ms, write 1 s. 5,000 items: read 2 s,
  write 4 s. The 0.45-0.95 s host stall at 5,000 items is accepted as a stress-size limit.
- M06-T04 topology stays PARTIAL (one monitor available).
- Supported Windows builds (Q-08): only Windows 11 builds actually tested.
- The feature ships off by default; gate G6 stays BLOCKED.

## D-022 · accepted · Release gate and storage answers (user decision, 2027-01-01)
- G6 stays blocked until the app itself re-applies written positions after an Explorer restart. Today only the
  test harness does.
- S1 is redefined as the 100-restart, 50-item run (M06-T01, passed with finding 2026-12-31). It replaces the
  500-item definition.
- D-010 stands: layout storage moves to SQLite. The current JSON code is to be replaced (new task).
