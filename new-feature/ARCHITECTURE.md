# Architecture

## 1. Design principles

1. Shell truth is external. Motiva's model is a *desired* state; Explorer's state is *actual*. The
   reconciler bridges them.
2. One writer. Only `NativeIconPositionController` calls shell position APIs. Everything else requests
   changes through it.
3. Pure logic is separate from COM/Win32. Coordinate maths, snapping, conflict resolution, and
   layout diffs are plain C++ and unit-testable without a desktop.
4. Ambient rendering is additive. It reuses `WallpaperManager` / `WallpaperWindow` /
   `D3DWallpaperRenderer`. It never owns icon state.
5. Reuse before new. Existing `DesktopScaling.h`, `VdDesktopModel.h`, `RecoveryState` atomic-write
   pattern, and `WallpaperManager` generation tokens are reused.

## 2. Existing components: reuse, refactor, untouched

| Component | Decision | Reason |
|---|---|---|
| `WindowsDesktopWallpaper` | **Reuse** (ambient layer attach); extend only with a read-only desktop-view locator | Already proven hierarchy code |
| `WallpaperManager` | **Reuse**; add a topology listener hook, no behaviour change | Per-monitor windows, attach/verify, Explorer restart |
| `WallpaperWindow` / `D3DWallpaperRenderer` | **Reuse** unchanged for ambient layer | DComp path is proven |
| `DesktopScaling.h` | **Reuse** for workspace-to-monitor scaling math | Header-only, tested |
| `VdDesktopModel.h` | **Reuse pattern** (pure model + tests); do not reuse its fake chrome | Preview only |
| `VirtualDesktopSession` / `Window` / `VdDesktopChrome` / `VdWallpaperSurface` | **Untouched** | Preview is a separate product mode; its fake icons must not be promoted |
| `SettingsManager` | **Extend** with `workspace/*` keys (flags, mode, feature enable) | QSettings already central |
| `LibraryDatabase` (`.mtv`) | **Untouched** | Playlists only; layout is not relational playlist data |
| `RecoveryState` | **Reuse the atomic-write pattern** (temp file + `MoveFileExW`), not the file | Different data lifetime |
| `WindowsShellIntegration` | **Untouched** (menus) | Different concern |
| `GlUi` / `GlWindow` | **Reuse** for the workspace settings UI and region labels (if any UI is drawn) | Existing house style |
| Binary Rain (all files) | **Untouched, do not depend on** | Explicit product rule |

## 3. Subsystems

Names follow the brief; changes are noted. Each has a contract in COMPONENT_CONTRACTS.md.

### Workspace core
- **WorkspaceCoordinator** — top-level owner, lifecycle (start/stop/enable), serialises commands from UI
  and reconciler. Lives on the GUI thread.
- **WorkspaceStateManager** — in-memory model (items, regions, groups, mode, viewport state). GUI thread
  only. Emits change notifications.
- **WorkspaceCoordinateEngine** — pure: workspace ↔ shell client ↔ monitor coordinates, DPI scaling.
  No threads, no Qt widgets. Testable.
- **LayoutPersistence** — layout stored in SQLite (D-010, accepted 2026-12-23); versioned. Schema and file location not yet designed (see DATA_MODEL, superseded JSON text).
- **WorkspaceRecoveryManager** — backups, rollback, migration, corruption handling
  (PERSISTENCE_AND_RECOVERY).

### Viewport subsystem
- **ViewportModeController** — Independent / Connected / Hybrid switch. *Hybrid is not a third mode;
  it is the ability to switch.* Scoped by MULTI_MONITOR_DESIGN.
- **MonitorTopologyManager** — `QScreen` tracking, add/remove, geometry, DPI, origin.
- **MonitorViewportManager** — per-monitor viewport records (what each monitor shows).
- **ViewportCamera** — pure math: pan/zoom bounds for a viewport.
- **IndependentViewportController / ConnectedViewportController** — apply the mode to ambient rendering
  and to *Motiva-owned* overlays. They do **not** drive native icon positions per monitor (not feasible).
- **ViewportInputController** — keyboard/tray/gesture input mapping to viewport commands (no hooks on
  Explorer input).

### Organization subsystem
- **SpatialRegionManager** — region CRUD, boundaries, labels (metadata + ambient drawing).
- **SmartGroupManager** — group membership and group move commands (group = logical set, not a shell
  object).
- **IconSpatialLayoutEngine** — pure: computes target positions for items (free, grid-snapped, grouped),
  resolves conflicts.
- **SnapEngine** — pure: snapping rules, alignment guides, tolerance.
- **IconIdentityResolver** — maps shell items to stable keys; candidate matching for renames.
- **IconInteractionBridge** — receives shell position change observations (after user drags), updates
  state. Observation only; no interception.

### Windows shell integration
- **NativeDesktopIconProvider** — STA thread; enumerates the desktop folder and returns `ShellItemSnapshot`s
  (key, display name, current position). Read-only.
- **NativeIconPositionController** — the *only* writer. Batches `SelectAndPositionItems`, reports per-item
  success/failure, verifies with `GetItemPosition`.
- **ShellStateReconciler** — compares snapshot vs. model, produces a `ReconcilePlan` (see PERSISTENCE §3).
- **ExplorerLifecycleMonitor** — `TaskbarCreated`, desktop window liveness, readiness polling.
- **NativeInteractionPreserver** — checks and enforces preconditions (auto-arrange, align) with consent;
  guards against window-style changes.

### Ambient visual subsystem
- **AmbientSceneEngine** — pure: produces the ambient scene description (region outlines, labels,
  colours) for each monitor from the viewport state. Does not draw.
- **NativeWallpaperRenderer** — existing `WallpaperWindow` + `D3DWallpaperRenderer` path, given frames
  from the scene engine or from the existing video/procedural sources.
- **WorkspaceVisualCoordinator** — connects the scene engine to renderers per monitor; handles play/pause.

## 4. Ownership and dependency rules

```
UI (MainWindow/settings)           ──▶ WorkspaceCoordinator
WorkspaceCoordinator               ──▶ WorkspaceStateManager, ViewportModeController,
                                       ReconcilePipeline, LayoutPersistence, WorkspaceRecoveryManager
ReconcilePipeline                  ──▶ NativeDesktopIconProvider (read), ShellStateReconciler,
                                       NativeIconPositionController (write)
ViewportModeController             ──▶ MonitorTopologyManager, MonitorViewportManager, ViewportCamera
WorkspaceVisualCoordinator         ──▶ AmbientSceneEngine, WallpaperManager (existing)
Pure engines (CoordinateEngine, SnapEngine, IconSpatialLayoutEngine, ViewportCamera, AmbientSceneEngine)
                                   ──▶ nothing platform-specific
```

Forbidden edges (would create cycles or leak COM):
- Pure engines must not include `shobjidl.h`, `ole32`, or Qt widget headers.
- `NativeDesktopIconProvider` must not know about regions or groups.
- `WallpaperManager` must not depend on `WorkspaceCoordinator`. Communication goes through a
  topology signal and a scene-provider interface.
- `WorkspaceCoordinator` must not call `WallpaperWindow` directly.

## 5. Threading

| Thread | Owns |
|---|---|
| GUI thread | WorkspaceStateManager, ViewportModeController, persistence requests, UI |
| Shell STA thread (new, one) | All COM calls: enumeration, position writes, reads |
| Existing wallpaper attach workers (QtConcurrent) | Unchanged |
| Render threads (existing, one per wallpaper window) | Unchanged |
| File I/O worker (new, optional) | Layout file writes (keeps GUI responsive); results posted back |

- GUI ↔ shell thread: queued signals with immutable value types (`ShellItemSnapshot`,
  `PositionBatch`, `PositionResult`).
- Only one position batch in flight. A new user command while a batch runs is coalesced (latest wins),
  and the in-flight batch finishes first.

## 6. Lifecycle

- Startup: load layout (recover if needed) → wait for shell readiness → reconcile (dry run) → show
  status → apply only if the user has enabled "apply on start" (default: **off** until M06 gate).
- Shutdown: flush layout (atomic), no shell writes on shutdown.
- Feature disable: restore the *original positions snapshot* taken at enable time, if the user chooses
  (see PERSISTENCE §6).

## 7. Error handling

- Every shell call returns a `Result` with `HRESULT`, the item key, and the step name.
- Retry only transient errors, max 3, with backoff. `E_ACCESSDENIED` / unknown → no retry, report.
- Failed writes keep the item in the model as `pending` with a reason; the UI shows it. They are not
  silently dropped.

## 8. Diagrams

See `ARCHITECTURE.md` §4 for the dependency graph. A rendered diagram is not required for planning.
