# Requirements

Each requirement has an ID, a priority (M = must, S = should, C = could), and the milestone that
delivers it. Feasibility status is in TECHNICAL_RESEARCH.md (`F-` IDs).

## Functional

| ID | Pri | Requirement | Milestone | Feasibility |
|---|---|---|---|---|
| FR-01 | M | Discover all desktop shell items and their stable identities | M01 | Unverified (PoC) |
| FR-02 | M | Read the current position of each native item | M01 | Unverified (PoC) |
| FR-03 | M | Set the position of a native item via supported APIs | M01 | Documented API; behaviour unverified |
| FR-04 | M | Restore saved positions after Explorer restart and Windows restart | M01/M06 | Unverified |
| FR-05 | M | Store a workspace layout as metadata only (never file moves) | M02 | Feasible |
| FR-06 | M | Map between workspace coordinates and shell client coordinates | M02 | Feasible (math); bounds limited |
| FR-07 | M | Reconcile saved layout with actual shell state; never silently discard | M02 | Feasible |
| FR-08 | M | Monitor topology tracking (add, remove, reorder, DPI, resolution) | M03 | Feasible |
| FR-09 | M | Independent viewport per monitor | M03 | **Not feasible for native icons** (see MD §3) |
| FR-10 | M | Connected viewport across monitors | M03 | Limited (shared desktop space) |
| FR-11 | M | Hybrid switch without duplicate or lost icons | M03 | Feasible if FR-09/10 are scoped |
| FR-12 | M | Visual regions with label and boundary, drawn by Motiva | M04 | Feasible |
| FR-13 | M | Free positioning of icons | M04 | Feasible (native) |
| FR-14 | S | Smart groups (logical membership) with group move | M04 | Feasible (batched native moves) |
| FR-15 | S | Optional snapping and alignment | M04 | Feasible in Motiva math; Explorer grid must be off |
| FR-16 | M | Conflict resolution when two items target one cell | M04 | Feasible |
| FR-17 | M | Ambient rendering behind icons via existing wallpaper pipeline | M05 | Feasible (existing) |
| FR-18 | M | Ambient rendering never changes native icon rendering or input | M05 | Feasible (z-order unchanged) |
| FR-19 | M | Feature can be disabled and layout restored | M06 | Feasible if FR-05 holds |
| FR-20 | S | Diagnostics: dump shell state and layout on demand | M01 | Feasible |

## Non-functional

| ID | Requirement |
|---|---|
| NFR-01 | No Explorer ListView internals used as the core mechanism. |
| NFR-02 | Every shell write goes through one controller with error reporting. |
| NFR-03 | A failed write never leaves Motiva believing the layout was applied. |
| NFR-04 | Layout writes are atomic (D-010: new SQLite database written beside the target, then swapped in); the last valid layout is kept as a backup. |
| NFR-05 | No UI thread blocking on shell enumeration or writes (see ARCHITECTURE §threading). |
| NFR-06 | Feature is off by default until M06 gate passes. |
| NFR-07 | Works with Windows Explorer restart without requiring a Motiva restart. |
| NFR-08 | No new third-party dependency without a decision record. |
| NFR-09 | Runs on the same Qt 6.12.0 / MinGW 13.1 toolchain as the rest of Motiva. |
| NFR-10 | Every behaviour claim in docs is marked verified, assumed, or open. |

## Explicitly out of scope

- Moving, renaming, copying, or deleting files for organization.
- Replacing the icon renderer or drawing icon bitmaps as a substitute for native items.
- Cloud sync of layouts.
- Per-user accounts; the layout is per Windows user profile.
