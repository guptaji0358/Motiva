# Risks and limitations

Severity: H / M / L. Likelihood: H / M / L. Status: open / mitigated-by-design / accepted.

## Hard limitations (documented platform behaviour)

| ID | Limitation | Consequence | Proposed handling |
|---|---|---|---|
| L-01 | Shell position API documented for visible items only | Unlimited canvas not supported unless E-04 proves otherwise | Bounded workspace baseline (TECH RESEARCH §4) |
| L-02 | All monitors show one shared desktop view | Independent native-icon layouts per monitor impossible | Shared icon layout + independent ambient layer (MD §3) |
| L-03 | Explorer ListView internals unsupported | No writes via `LVM_*` | Not used |
| L-04 | Explorer owns icon rendering and interaction | Motiva cannot style icons | Ambient regions and labels only |
| L-05 | Auto-arrange and align-to-grid override positions | Writes can be ignored | Preconditions + consent |

## Risk register

| ID | Risk | Sev | Lik | Mitigation | Status |
|---|---|---|---|---|---|
| R-01 | Explorer restart invalidates COM handles; crash loop | H | M | Dedicated STA thread, re-acquire on `TaskbarCreated`, budgeted retries (SHELL §5) | open |
| R-02 | Shell position writes silently not persisted | H | M | `verify` after every batch; `Ok` only on observed match (CONTRACTS) | open |
| R-03 | Layout store corruption / torn write (SQLite, D-010) | H | L | Atomic replace, checksum, quarantine, last-known-good (PERSISTENCE §2) | mitigated-by-design |
| R-04 | User's icons lost or moved unexpectedly | H | M | Snapshot at enable; never auto-prune; dry-run reconcile; default off for apply | mitigated-by-design |
| R-05 | Concurrent user drag and Motiva write fight | M | M | User command wins; pending cancelled (PERSISTENCE §5) | open |
| R-06 | DPI scaling mismatch causes drift | M | M | Store dpi per monitor; verify after write; E-05 | open |
| R-07 | Duplicate monitor IDs (identical models) | M | L | EDID serial + order fallback + warning | open |
| R-08 | Renamed/moved files lose group membership | M | M | Identity rules, rename candidates, ask when ambiguous | open |
| R-09 | Preview code confused with the real feature (fake icons) | M | M | Separate module, explicit docs rule, no shared fake-icon code | mitigated-by-design |
| R-10 | Feature slows Explorer or logon | M | L | Batches, coalescing, no polling below 1 s, measure in M06 | open |
| R-11 | Off-screen coordinates accepted now but dropped later | H | M | Clamp by default; only enable off-screen after proof across restart | open |
| R-12 | Undocumented shell behaviour changes in future Windows builds | M | M | Compatibility matrix per build (research/COMPATIBILITY_MATRIX.md) | open |
| R-13 | Antivirus / policy blocks shell COM or registry writes | L | L | Report `PreconditionFailed`; no bypass | open |
| R-14 | Binary Rain dependency sneaks in via shared GL/wallpaper code | M | L | Code review checklist; grep gate in TEST_STRATEGY | open |
| R-15 | Scope creep into a file manager | H | M | PRODUCT_VISION non-goals; reviewer checklist | open |
| R-16 | Rapid Explorer restarts make tests misleading (already seen in project logs) | M | H | Space test cycles; record timestamps; repeat runs | open |

## Open questions (must be answered by experiments or user decisions)

| ID | Question | How to answer | Owner |
|---|---|---|---|
| Q-01 | Can items be placed at offscreen coordinates and keep them across restart? | E-04 in M01 | Experiment |
| Q-02 | Does `IFolderView` on the desktop work on the target Windows 11 build? | E-01 | Experiment |
| Q-03 | Is the desktop position precision and origin consistent across DPI? | E-05, E-06 | Experiment |
| Q-04 | Accept "shared icon layout + independent ambient layer" as the meaning of independent viewports? | **Answered: yes (2026-12-15), D-012 accepted 2026-12-23.** | User |
| Q-05 | Is the bounded workspace acceptable as v1 if Q-01 fails? | **Answered (D-011, 2026-12-12).** | User |
| Q-06 | Should Motiva ever change Auto arrange / Align to grid on the user's behalf? | **Answered: never without explicit consent (2026-12-23).** | User |
| Q-07 | Is per-group membership limited to one group in v1? | **Answered: yes (D-015 accepted 2026-12-23).** | User |
| Q-08 | Which Windows builds are in the support matrix? | **OPEN. Not answered.** | User |

## G6 blockers (release gate, decided 2026-12-23: BLOCKED)

G6 requires (IMPLEMENTATION_ROADMAP): I3 and S1 passed; regression suite green; docs complete. The status
below is from recorded evidence only. "Owner" is listed only where the source names one.

| # | Blocker | Current status (evidence) | Owner |
|---|---|---|---|
| G6-1 | I3 Explorer restart test not passed | No recorded pass found in new-feature/ (I3 defined in TEST_STRATEGY). Not run. | None recorded |
| G6-2 | S1 soak not passed | Not recorded as run. The 2026-12-16 M06-T01 run (100 restarts, 50 items) recorded zero data loss but 50/50 position drift every cycle, so it does not pass. research/m06-t01-soak.md | None recorded |
| G6-3 | Written positions do not survive Explorer restart | Observed in research/m06-t01-soak.md (2026-12-16). Links to R-02 and R-11, both open. | None recorded |
| G6-4 | Regression suite not green | 2026-12-23 scratch run: 37 suites, 650 passed, 1 failed, 5 skipped. The failing suite PerfIntelligenceTests cannot start: `scripts/tools/mock-perf/dev_private_key.pem` (gitignored) is absent in this worktree. Environment cause; still not green. | None recorded |
| G6-5 | Docs complete not confirmed | Stale status fixed in README, PROGRESS and M06 milestone on 2026-12-23. Other new-feature/*.md not fully audited. Layout persistence text rewritten for SQLite (2027-01-01). | None recorded |
| G6-6 | M06 hardware and soak runs approved but not executed | M06-T01, T03, T04 approved under D-018 on 2026-12-23. None executed. | User (approver) |
| G6-7 | Windows build support matrix open | Q-08 open; COMPATIBILITY_MATRIX has one row (10.0.26300). | User |

## Unresolved items that are not decisions (keep open)

- O-ID-1: stability of `IShellItem::GetDisplayName(SIGDN_FILESYSPATH)` across items (WINDOWS_SHELL_INTEGRATION). Open; implementation evidence needed.
- O-ID-2: whether to add the NTFS file ID as a second identity signal (DATA_MODEL). Open; decide after M01 evidence.
- D-019 limitation: the ambient overlay is not drawn under video frames. Open decision for T04/T05 (M05).
- Layout store (D-010, SQLite): implemented and tested in temp folders; no application code saves a layout yet.

## Non-blocking unknowns

- Whether tray or hotkey input is sufficient for viewport navigation (ViewportInputController).
- Accessibility of region labels (GL items have no screen-reader support, existing limitation).
