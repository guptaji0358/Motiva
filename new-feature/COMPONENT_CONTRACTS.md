# Component contracts

Contracts are C++-style intent. Exact signatures are decided in the milestone that creates the class
and recorded in its header. Types are value types unless marked otherwise.

## Value types (shared, `scripts/include/workspace/Types.h`, to be created in M02)

```cpp
struct WorkspacePoint { double x; double y; };          // workspace units (logical px)
struct WorkspaceRect  { WorkspacePoint topLeft; double w; double h; };
struct ShellPoint     { int x; int y; };                 // shell client px, desktop view origin
struct ItemKey        { QString value; };                // normalized identity, see DATA_MODEL
struct ShellItemSnapshot {
    ItemKey key; QString displayName; QString parsingName;
    ShellPoint position; bool positionKnown; bool isFolder; bool isShortcut;
};
struct PositionCommand { ItemKey key; ShellPoint target; };
struct PositionBatch   { quint64 batchId; QList<PositionCommand> commands; };
struct PositionResult  { quint64 batchId; ItemKey key; HRESULT hr; ShellPoint observed; QString step; };
```

## NativeDesktopIconProvider (shell thread)

| Method | Contract |
|---|---|
| `start()` / `stop()` | Creates/destroys the STA thread. Idempotent. |
| `snapshot()` → `Result<QList<ShellItemSnapshot>>` | Read-only. Fails with `NotReady` if the desktop view is missing. |
| `isReady()` → bool | True when view and item count are available. |
| signal `viewInvalidated(reason)` | Emitted on `TaskbarCreated`, failed call, or view change. |

Must not: write positions, change view options, call Motiva code above the shell layer.

## NativeIconPositionController (shell thread, single writer)

| Method | Contract |
|---|---|
| `apply(PositionBatch)` → `Result` | Runs `SelectAndPositionItems` per item; returns one `PositionResult` per command. |
| `verify(QList<ItemKey>)` | Reads back via `GetItemPosition`; reports mismatches. |
| precondition check | Refuses to write if auto-arrange is on (reports `PreconditionFailed`). |

Invariants: a result is `Ok` only if `verify` observed the target within tolerance (±2 px, to be
confirmed in M01). Every command yields exactly one result.

## ShellStateReconciler (pure function + thin adapter)

```
ReconcilePlan reconcile(const WorkspaceModel& desired,
                        const QList<ShellItemSnapshot>& actual,
                        const ReconcileOptions& opts);
```
`ReconcilePlan` contains: `toPosition`, `addedUnknown` (new shell items → default placement),
`removedFromShell` (kept in model as `missing`, never deleted automatically), `renameCandidates`,
`conflicts`, `preconditionIssues`. Pure: no I/O.

## LayoutPersistence

| Method | Contract |
|---|---|
| `load()` → `Result<WorkspaceModel, LoadError>` | Validates schema version and checksum; reports corruption. |
| `save(model)` → `Result` | New database built beside the target, read back, then swapped in; keeps N backups (see PERSISTENCE §2). |
| `exportSnapshot()` / `importSnapshot()` | Optional diagnostics (M06). |

## WorkspaceRecoveryManager

| Method | Contract |
|---|---|
| `onLoadFailed(LoadError)` → `RecoveryAction` | Choose: restore backup N, start empty with warning, or ask user. Never overwrite the bad file before it is copied aside. |
| `snapshotBeforeMigration()` | Copies the file before any schema migration. |
| `rollback(to)` | Restores a named backup into the model, then reconciles. |

## ViewportModeController

| Method | Contract |
|---|---|
| `setMode(Mode)` | Modes: `Independent`, `Connected`, `Hybrid` (hybrid = a per-session switch policy; see MD). Emits `modeChanged`. |
| `viewportFor(MonitorId)` → `WorkspaceRect` | Current viewport record. |
| `panTo(MonitorId, WorkspacePoint)` | Clamped by `ViewportCamera`. Only affects Motiva-owned rendering. |

## MonitorTopologyManager

Wraps `QGuiApplication::screens()`; emits `topologyChanged(TopologyDiff)` with added / removed /
moved / DPI-changed monitors, debounced 500 ms (to be measured in M03). Stable `MonitorId` from
device name + EDID-derived ID where available, else device name + index with a warning
(duplicate display names are a known risk, RISKS R-07).

## SpatialRegionManager / SmartGroupManager / SnapEngine

Pure model mutations returning `Result` (validation: no empty names, no overlap rules unless allowed,
max count). Membership is by `ItemKey`. Groups never store positions for their members except as an
offset relative to the group anchor.

## IconSpatialLayoutEngine (pure)

```
LayoutResult computeTargets(const WorkspaceModel&, const LayoutRequest&, const ShellMetrics&);
```
`LayoutRequest` = which items, which mode (free/grid/grouped), snap on/off. `LayoutResult` = targets
+ unplaceable items + conflict list. Deterministic for the same input (needed for tests).

## AmbientSceneEngine (pure)

Input: viewport per monitor, regions, monitor geometry. Output: per-monitor `AmbientScene` (region
rectangles, labels, colours from the Motiva theme). No Qt widgets, no drawing.

## WorkspaceVisualCoordinator

Consumes `AmbientScene`s and passes them to `WallpaperManager`'s existing windows through a
`IAmbientSceneSink` interface (created in M05). WallpaperManager is not aware of workspaces.

## Error model (all contracts)

`Result<T>` = `{ ok, value | Error{ code, hresult, component, message, recoverable } }`. Codes:
`NotReady`, `PreconditionFailed`, `ShellCallFailed`, `VerifyMismatch`, `CorruptLayout`,
`SchemaTooNew`, `IoFailed`, `Cancelled`, `InvalidInput`.
