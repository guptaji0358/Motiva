# Windows shell integration

## 1. What Motiva already does with the shell (verified)

| Area | Location | Notes |
|---|---|---|
| Desktop hierarchy discovery | `scripts/src/WindowsDesktopWallpaper.cpp` | Progman/WorkerW search, `0x052C`, `SHELLDLL_DefView` z-order |
| Wallpaper attach/verify | `scripts/src/WallpaperManager.cpp` | Per-monitor windows, generation tokens, `TaskbarCreated` |
| Explorer right-click menu | `scripts/shell/MotivaShell.*`, `scripts/src/WindowsShellIntegration.cpp` | COM `IExplorerCommand` in `MotivaShell.dll`, HKCU registry |
| Start menu shortcut | `WindowsShellIntegration.cpp` `CreateStartMenuShortcut` | `IShellLink` |
| Single instance / IPC | `InstanceIpc.cpp` | `WM_COPYDATA` |

None of these move icons. The feature will be the first code that writes desktop item positions.

## 2. Ownership boundary (the rule for every task)

| Owner | Responsibilities |
|---|---|
| Explorer | Identity of items, open, rename, delete, selection, drag, icon bitmap, label rendering |
| Motiva ambient layer | Background pixels behind icons (existing wallpaper windows) |
| Motiva workspace | Coordinates, regions, groups, layout metadata, reconciliation |
| User filesystem | Untouched. Motiva never moves, renames, or deletes files for layout |

## 3. The supported position API

`IFolderView::SelectAndPositionItems` and `IFolderView::GetItemPosition` on the desktop's folder view
(see TECHNICAL_RESEARCH §2.1). Acquisition chain (to be proven in M01):

```
CoCreateInstance(CLSID_ShellWindows) -> IShellWindows
  FindWindowSW(CSIDL_DESKTOP) -> IDispatch -> IServiceProvider
  QueryService(SID_STopLevelBrowser) -> IShellBrowser
  QueryActiveShellView -> IShellView -> QueryInterface(IFolderView)
```

Rules for the adapter (`NativeDesktopIconProvider`):
- Every COM call is on one dedicated STA thread (`CoInitializeEx(COINIT_APARTMENTTHREADED)`).
- Never cache an `IFolderView` across an Explorer restart. Re-acquire on `TaskbarCreated` and on any
  `E_*` / `RPC_E_*` failure.
- Enumerate with the folder view and the desktop `IShellFolder`; compare by PIDL-derived key.

## 4. Preconditions the shell imposes

- Desktop **Auto arrange icons** must be off. With it on, Explorer re-sorts positions and writes
  are overwritten. `ShellStateReconciler` detects it (the setting is read from
  `HKCU\Software\Microsoft\Windows\Shell\Bags\1\Desktop`, to be verified in M01, not yet read).
- **Align icons to grid** must be off (per Raymond Chen). Motiva's own snapping replaces it.
- Motiva changes these settings only with explicit user consent and records the previous values
  for rollback. The default is "detect and warn", not "change".

## 5. Explorer restart and crash

- Detection: `TaskbarCreated` broadcast (already used), plus a periodic liveness check of the desktop
  window handle (`ExplorerLifecycleMonitor`, to be built in M01).
- Response: discard all shell handles, wait for the desktop folder view to be ready (poll for
  `SHELLDLL_DefView` + a successful `IFolderView::ItemCount`), reconcile (PERSISTENCE_AND_RECOVERY §3),
  then re-apply the last valid layout in one batch.
- Failure budget: if the view is not ready after 30 s, stop writing and surface a status message.
  Do not loop.

## 6. Identity

- A shell item's display name is not unique (two files named "Notes" in different folders can both
  appear as "Notes" when they are shortcuts).
- Key = normalized parsing name (full path of the source file or shortcut, lower-cased, no trailing
  separator), plus the item type (file/folder/shortcut) when available.
- Renames and moves change the key. Reconciliation treats an unmatched key that has a
  probable match (same target, same size/time) as a rename candidate; otherwise it is removed.
- Open question O-ID-1: whether `IShellItem::GetDisplayName(SIGDN_FILESYSPATH)` is stable for
  desktop shortcuts vs. the `.lnk` file path. Verify in M01.

## 7. Native interaction preservation

- Motiva must not subclass or hook the desktop ListView, must not send input to it, and must not
  change `WS_EX_*` flags on `SHELLDLL_DefView`, `SysListView32`, or Progman.
- Motiva's windows stay behind `SHELLDLL_DefView` (existing behaviour). Selection rectangle and
  click-through remain Explorer's.
- Motiva draws region outlines and labels only in the ambient layer, never over icons, so hit-testing
  is unchanged.
- Drag-and-drop: Explorer's native drag. Motiva may observe position changes after a drop
  (diagnostics), never intercept the drop.

## 8. Things Motiva must never do

- Create shell items that represent user content (fake icons, mirrored icons).
- Use `SetWindowPos` on Explorer windows to reposition icons.
- Inject code into `explorer.exe`.
- Write icon positions directly into Explorer's `Bags` registry values as a primary mechanism.
  (Registry reads for diagnostics are allowed.)
