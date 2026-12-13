# Implementation roadmap

## Order and gates

```
M01 Native icon PoC ──gate G1──▶ M02 Spatial engine ──▶ M03 Viewport system ──┐
                                        │                                     │
                                        └──────▶ M04 Organization engine ◀────┘
                                                            │
M05 Ambient rendering  (needs M03 topology + M04 regions; may start its
                        pure-scene part after M02 in parallel)
                                                            │
M06 Reliability, compatibility, release ◀───────────────────┘
```

| Gate | Condition to pass | If it fails |
|---|---|---|
| **G1 (after M01)** | **CLOSED 2026-12-12: fallback taken.** Off-screen not retained (T07). Desktop view and enumeration verified (T01–T02). | Bounded workspace adopted (D-011). M02 and M03 proceed on it. |
| G2 (after M02) | U1+U2 green. Reconcile dry-run works on real desktop (I1). | Fix model; no UI work. |
| G3 (after M03) | Topology tests I4 run or recorded `NOT RUN` with reason. Independent-mode decision (Q-04) answered by user. | Ship connected + ambient only. |
| G4 (after M04) | Organization pure tests green; live write tests I2 pass for free, region, group move. | Limit to free placement. |
| G5 (after M05) | Ambient layer does not change icon hit-testing (manual check). Existing wallpaper tests still pass. | Keep ambient off by default. |
| G6 (release) | I3 and S1 passed; regression suite green; docs complete. | Stay in preview / opt-in. |

## Milestone summary

| ID | Name | Depends on | Primary risk | Deliverable |
|---|---|---|---|---|
| M01 | Native icon PoC | none | Shell API unusable or off-screen unsupported | **done.** `research/` results; Rust PoC under `scripts/tools/NativeIconPoc/` (non-production, not shipped) |
| M02 | Global spatial engine | M01 | Identity mismatch | Value types, coordinate engine, layout persistence, reconciler |
| M03 | Multi-monitor viewport | M02 | Topology bugs | Topology manager, viewport records, mode switch |
| M04 | Organization engine | M02 (M03 for viewport-aware placement) | Conflicts, partial group moves | Regions, groups, snapping, conflict resolution |
| M05 | Ambient rendering | M03, M04 (pure scene part after M02) | Wallpaper regressions | Scene engine, sink interface, renderer wiring |
| M06 | Reliability and release | M01–M05 | Unknown Windows builds | Soak tests, compatibility matrix, opt-in release, docs |

## Explicitly deferred

- Cloud sync of layouts.
- Multiple layouts per user with named switching (after M06).
- Automatic "apply on Explorer restart" (default off until G6).

## Assumption changes after G1 (2026-12-12, D-011)
- **Workspace is bounded in v1.** The coordinate engine takes workspace bounds as data (configurable), so a larger workspace can be added in a later version without changing the model.
- **Positions are clamped to bounds** before any shell write. Off-screen coordinates are never written (R-11).
- **Native writes stay visible-only.** Only `SelectAndPositionItems` on items inside the visible desktop is used.
- **Align-to-grid and auto-arrange are preconditions** (D-008). Motiva reports them and does not change them. Positions are verified after write and may snap to grid; verify must accept snapped results and report them.
- **Explorer restart can reflow icons** (M01 T06/T07). Reconcile must treat a restart as a reconcile trigger, not as proof that positions are retained. Auto-apply stays off (D-009).
- **Production adapters are new C++ code.** The M01 probe is Rust and is not reused. Its COM call sequence is the reference.
- M03 and M04 are not changed by this decision beyond the bounded coordinate space.
