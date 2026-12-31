# Organization engine

## 1. Concepts

| Concept | Is it a shell object? | Stored as | Moves icons? |
|---|---|---|---|
| Icon (shell item) | Yes (Explorer) | Key + workspace position | Only via the position controller |
| Region | No | Rect + label + style | No; drawn in ambient layer |
| Group | No | Member keys + anchor | Yes, as a batched move of members |
| Snap grid | No | Grid + tolerance | No; applied when computing targets |

Regions never contain copies of icons. Groups never create folders on disk.

## 2. Free positioning (FR-13)

- User drags an icon **natively** in Explorer. Motiva observes the resulting position (via
  `IconInteractionBridge`, on the next snapshot) and updates the workspace position.
- Motiva may also move an icon on request (context command or UI). Goes through
  `IconSpatialLayoutEngine` → `NativeIconPositionController`.
- If the user moves an icon while Motiva has a pending write for it, the user's move wins and the
  pending write is dropped with a status note.

## 3. Visual regions (FR-12)

- Rect in workspace units. Labels and subtle boundary drawn by `AmbientSceneEngine`.
- Regions may overlap; overlap is allowed but warned.
- Deleting a region never moves its icons.
- Regions are shown on the ambient layer only; they never overlay icons (hit-testing unchanged).

## 4. Smart groups (FR-14)

- Membership is by key. An item can belong to at most one group in v1 (decision D-015, accepted 2026-12-23;
  simpler conflict rules).
- Group anchor + member offsets. Group move = compute new anchor → targets for all members → one
  `PositionBatch`.
- Group move is atomic from the model's view: if any member fails, the group is marked `partial` and
  the failed members are listed. No automatic retry beyond the transient policy.

## 5. Snapping (FR-15)

- Grid snap: round target to `gridPx` (default 96 workspace px) with `tolerancePx`.
- Alignment guide: snap to a neighbour's x or y within tolerance (computed from the model, not from
  Explorer).
- Explorer's own *Align to grid* must be off (precondition). Motiva's snapping is the only snapping.
- Snapping is applied to targets only; it never rounds stored positions of items the user placed
  natively without an explicit "snap all" action.

## 6. Conflict resolution (FR-16)

| Conflict | Rule |
|---|---|
| Two items target the same cell | Keep the one already verified at that position; move the other to the nearest free cell (spiral search, bounded at 64 steps). If none, mark `unplaceable`. Both verified: move nothing and report. Neither verified: the lower item ID keeps the cell and the other moves. |
| Target outside visible desktop | Clamp to the visible rectangle for the current topology. Record `clamped`. Never write off-screen unless E-04 proves it safe. |
| Item deleted from shell | Keep in model as `missing`. Region/group membership kept. Never auto-prune. |
| Item renamed | Auto-match only by NTFS file ID equality (DATA_MODEL §Identity). No ID or a different ID: the old item stays `missing` and is reported. No dialog. |
| Two shell items with same key (should not occur) | Log, keep first, report. |
| Item on a region boundary | Half-open, as in `SpatialRegionManager`: the left and top edges are inside, the right and bottom edges are not. |
| Group member would land outside bounds | The member fails (not clamped, not written) and the group is marked `partial`. |
| Placement overlaps a region | Allowed with a warning. Nothing is moved because of it. |

The last three rows and the tie and rename rules were decided by the user on 2026-12-31 (O-T06-1 to
O-T06-5).

## 7. Pure-logic tests (M04)

- Grid rounding, tolerance boundaries, spiral search, clamp, group move maths, region overlap, rename
  candidate selection. All run without a desktop.

## 8. Open questions

- O-ORG-1: Do groups need nested groups? Proposed: no in v1.
- O-ORG-2: Should free-placed items on the same region be auto-arranged on region resize? Proposed: no.
