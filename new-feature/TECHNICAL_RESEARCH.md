# Technical research

Sources: repository inspection (2026-12-12) and Microsoft documentation plus a Raymond Chen article
found by web search. Nothing here was executed on a live desktop. Experiments are in
`research/EXPERIMENT_LOG.md`.

Legend: **[V]** verified by reading the repo or docs · **[A]** assumed, not tested · **[O]** open question.

## 1. Repository findings

- **[V]** No code in `scripts/` calls `IFolderView`, `IShellView`, `IShellFolderView`,
  `SelectAndPositionItems`, `GetItemPosition`, `SetItemPos`, or `IShellWindows`. Source grep on
  `scripts/src` and `scripts/include`.
- **[V]** `WindowsDesktopWallpaper.cpp` finds Progman/WorkerW, sends `0x052C`, parents Motiva's wallpaper
  HWND as a child behind `SHELLDLL_DefView`, and runs a read-only probe of the desktop `SysListView32`
  (`LVM_GETBKCOLOR`-style queries) for diagnostics.
- **[V]** The wallpaper window is therefore *below* the icon layer. Icons are drawn over it by Explorer.
- **[V]** `WallpaperManager` has one `WallpaperWindow` per monitor, attaches on a worker thread,
  retries for 300 ms, verifies with `presentedFrameCount` after 700 ms, uses a generation counter, and
  handles `TaskbarCreated` (Explorer restart).
- **[V]** `D3DWallpaperRenderer` uses DirectComposition + D3D11 because Progman carries
  `WS_EX_NOREDIRECTIONBITMAP`.
- **[V]** `VirtualDesktopSession`, `VirtualDesktopWindow`, `VdDesktopChrome`, `VdWallpaperSurface` form a
  Preview that never touches the real desktop. `VdDesktopChrome` paints fake icons; that is preview-only.
- **[V]** `SettingsManager` is QSettings. `LibraryDatabase` is SQLite `.mtv` schema 9 for playlists.
- **[V]** No explicit `SetProcessDpiAwareness` / DPI manifest call was found in `scripts/src`. Qt 6
  defaults and the manifest must be checked before the DPI work (open question O-DPI-1).
- **[V]** Known issue: multi-monitor with two displays was never tested (`.claude/memory/known-issues.md`).
- **[V]** Existing tests: `scripts/tests/` (Desktop scaling, VD model and GUI, Native bridge, etc.).

## 2. Windows shell API findings

### 2.1 IFolderView::SelectAndPositionItems
- **[V]** Documented on Microsoft Learn (`shobjidl_core.h`). Selects and positions items **visible in the
  folder's view**. Takes item count, PIDLs, point array, flags (e.g. `SVSI_POSITIONITEM`).
- **[V]** Companion `IFolderView::GetItemPosition` reads an item's upper-left position.
- **[V]** Raymond Chen (Old New Thing, 2013 and 2021 posts; devblogs ?p=4933, ?p=105948) describes saving and
  restoring desktop icon positions with this method, and advises turning off *Auto arrange* and *Align to
  grid* first. He also states that direct ListView manipulation is not supported and broke after
  Windows 10 1809.
- **[A]** Obtaining the desktop `IFolderView`: `IShellWindows` → find the window for the desktop
  (`CSIDL_DESKTOP`) → `IServiceProvider` → `IShellBrowser::QueryActiveShellView` → `IFolderView`.
  Standard pattern; not yet executed in this repo (PoC M01).
- **[A]** Positions are in the shell view's client coordinates (physical pixels, relative to the desktop
  view's origin). Multi-monitor origin and DPI interaction unverified.
- **[O]** Whether items can be given coordinates outside the current visible desktop rectangle and retain
  them after Explorer restart, display change, or sign-out. Documentation says "visible items" only.

### 2.2 IShellFolderView::SetItemPos / GetItemPosition (legacy)
- **[V]** `IShellFolderView::SetItemPos` exists (`shlobj_core.h`). Newer code should prefer
  `IFolderView`. Keep as fallback only if M01 finds `IFolderView` unusable on a target build.

### 2.3 Direct ListView messages (`LVM_SETITEMPOSITION`, etc.)
- **[V]** Not supported by Microsoft; Raymond Chen notes it broke after 1809. **Rejected** as core mechanism
  (NFR-01). Read-only probes stay in diagnostics.

### 2.4 Desktop enumeration and identity
- **[A]** Enumerating shell items with `IFolderView::Items` / `IShellFolder::EnumObjects` on the desktop
  folder (`CSIDL_DESKTOP` + `CSIDL_COMMON_DESKTOPDIRECTORY`). Identity must be a parsing name or PIDL-derived
  key, not the display name (duplicate display names are possible).
- **[O]** Stable identity across renames: a rename changes the parsing name. Motiva must treat it as
  "removed + added" unless file-system IDs are used (see DATA_MODEL §Identity).

### 2.5 Explorer lifecycle
- **[V]** Explorer restart is observable via `TaskbarCreated` (already handled by WallpaperManager).
- **[A]** After restart, shell COM objects obtained earlier are invalid; all handles must be re-acquired.
- **[O]** Timing between `TaskbarCreated` and the icon layer being ready (WallpaperManager notes this at
  `scripts/src/WallpaperManager.cpp` ~line 685).

## 3. Feasibility of the product requirements

| Requirement | Verdict |
|---|---|
| Free icon placement inside the visible desktop | Likely feasible (PoC M01) |
| Regions drawn behind icons | Feasible (Motiva ambient layer) |
| Groups moved as a unit | Feasible (batched SelectAndPositionItems) |
| Unlimited scrolling canvas of native icons | **Not supported by documented APIs.** Blocked on [O] above |
| Independent per-monitor viewports of native icons | **Not feasible.** All monitors show the same shell desktop; one icon can occupy one position |
| Connected multi-monitor canvas | Feasible within the shell's virtual desktop rectangle only |

## 4. Viable alternatives if M01 disproves off-screen positions

1. **Bounded workspace (recommended baseline):** workspace = the union of the desktop rectangle the shell
   actually shows. Regions, groups, snapping, and the ambient layer work inside it. Fully supported.
2. **Layout pages:** the user saves several full arrangements inside the visible area and switches between
   them. Every item must be visible in each page, so this is a rearrangement tool, not a larger canvas.
3. **Parking area:** items not on the current page are moved to a corner where they overlap. Native and
   selectable, but cramped. Only acceptable as an explicit, documented degraded mode.
4. **Windows Explorer "Show desktop icons" toggle:** global only; cannot hide per item.
5. **Moving files on disk:** rejected. Violates the identity and filesystem rules.

## 5. Things that must be proven by experiment (see milestones/M01)

- E-01 Desktop `IFolderView` acquisition on this machine (Windows 11 build 26300).
- E-02 Read and set position of a known test shortcut on the desktop, with auto-arrange and align off.
- E-03 Position persistence after Explorer restart (`taskkill` + relaunch of `explorer.exe`, done only in an
  isolated test with a test shortcut created by the experiment).
- E-04 Off-screen coordinates accepted? Retained after restart?
- E-05 DPI behaviour at 100% / 150% scaling.
- E-06 Second monitor: coordinate origin and per-monitor coordinates.

Experiments that modify the user's real desktop require explicit user approval first.

## 6. Sources

- Microsoft Learn — IFolderView::SelectAndPositionItems: https://learn.microsoft.com/en-us/windows/win32/api/shobjidl_core/nf-shobjidl_core-ifolderview-selectandpositionitems
- Microsoft Learn — IFolderView::GetItemPosition: https://learn.microsoft.com/en-us/windows/desktop/api/shobjidl_core/nf-shobjidl_core-ifolderview-getitemposition
- Raymond Chen — Manipulating the positions of desktop icons (2013): https://devblogs.microsoft.com/oldnewthing/?p=4933
- Raymond Chen (2021) — supported API vs ListView: https://devblogs.microsoft.com/oldnewthing/20211122-00/?p=105948
