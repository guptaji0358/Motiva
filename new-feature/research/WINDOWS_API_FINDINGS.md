# Windows API findings

Status key: **[V]** verified by repo or docs, **[A]** assumed, **[O]** open, **[X]** observed in an experiment.
Observed entries are marked [X] and cite a log in `research/logs/`.

| API / area | Finding | Status | Source |
|---|---|---|---|
| `IFolderView::SelectAndPositionItems` | Documented; positions items visible in the view; flags incl. `SVSI_POSITIONITEM` | [V] doc, [A] behaviour | Microsoft Learn `shobjidl_core.h` |
| `IFolderView::GetItemPosition` | Returns upper-left position of an item | [V] doc | Microsoft Learn |
| Save/restore icon positions | Recommended approach; turn off Auto arrange and Align to grid first | [V] per author | Raymond Chen, devblogs ?p=4933 (2013) |
| Direct ListView writes | Unsupported; broke after Windows 10 1809 | [V] per author | devblogs ?p=105948 (2021) |
| `IShellFolderView::SetItemPos` | Legacy interface exists | [V] doc | Microsoft Learn `shlobj_core.h` |
| Desktop view acquisition chain | Via `IShellWindows` / `IServiceProvider` / `IShellBrowser` | [X] T01 PASS (log poc-2026-12-12-T01-T03.log) | Rust probe |
| `FindWindowSW` desktop lookup | `CSIDL_DESKTOP` as the class returned S_OK with no dispatch; `SWC_DESKTOP` (0x08) with empty location works | [X] | T01 run, Rust probe |
| `IFolderView::Item` / `ItemCount` / `GetItemPosition` | Enumerates 24 desktop items; positions readable; names via `SHGetNameFromIDList` | [X] T02 PASS | log poc-2026-12-12-T01-T03.log |
| `IFolderView2::GetCurrentFolderFlags` | Auto arrange OFF, Align to grid ON on the dev machine | [X] T03 PASS | log poc-2026-12-12-T01-T03.log |
| Off-screen coordinates | Not documented as supported | [O] | E-04 |
| Explorer restart | Handles invalid; `TaskbarCreated` broadcast | [V] (repo uses it) | `WallpaperManager.cpp` |
| Desktop `SHELLDLL_DefView` / `SysListView32` in Motiva | Motiva parents wallpaper below it | [V] | `WindowsDesktopWallpaper.cpp` |
| Monitor coordinates / DPI for shell | Not yet measured | [O] | E-05, E-06 |

## Documentation read so far
- Not yet read in full (search snippets only): see list below. Observed behaviour above is from the T01–T03 run.
- Microsoft Learn `IFolderView::SelectAndPositionItems`: search snippet only (remarks not read).
- Raymond Chen posts: search snippets read.
- To complete: read the full Learn pages for `IFolderView`, `IFolderView::GetItemPosition`,
  `IShellWindows`, `IServiceProvider`, and `CSIDL_DESKTOP` constants. Record here.

## M01 observations (2026-12-12, [X])
- `SelectAndPositionItems(1, pidl, POINT, SVSI_POSITIONITEM)` accepted the call and set a visible position, but with align-to-grid ON the result snapped to a grid cell (target 100,100 -> 112,124). [X] poc-2026-12-12-T05-set-100-100.log
- Off-screen (-5000,-5000) read back exactly before a restart, then the item was at (302,0) after an Explorer restart. Off-screen placement is NOT retained. [X] poc-2026-12-12-T07-*.log
- Explorer restart re-laid out the desktop: 22 of 24 original icons changed position, though the tool wrote only its own test item. [X] poc-2026-12-12-snapshot-before.log vs poc-2026-12-12-T08-recheck.log
- After deleting an item, the IFolderView list can keep it for several seconds (stale). Recheck after a delay before concluding. [X]
