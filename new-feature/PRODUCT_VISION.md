# Product vision

## Statement

Motiva enhances the native Windows desktop. It does not imitate it. Real Windows icons stay real
Windows icons. Motiva adds spatial organization, regions, grouping, multi-monitor navigation and an
ambient visual layer around them.

## Goals

1. Let the user arrange native desktop icons freely, with optional regions and smart groups.
2. Give the desktop a larger navigable workspace where the platform makes that possible.
3. Let each monitor show a chosen part of the workspace, or let monitors act as one continuous
   workspace (see MULTI_MONITOR_DESIGN.md for what is actually achievable).
4. Render an ambient environment behind the icons, using the existing Motiva wallpaper pipeline.
5. Never lose or duplicate an icon, and never lose the user's last valid layout.

## Non-goals

- Not a replacement for Windows Explorer; Explorer keeps identity, open, rename, delete, selection,
  native drag, and icon rendering.
- Not a separate file manager.
- Not a desktop made of duplicate or fake icons.
- Not a conventional MP4/PNG live wallpaper (that exists already as Motiva's wallpaper feature).
- Not a widget desktop.
- Not Binary Rain. No Binary Rain concepts, code, dependencies, or visual style.

## Who it is for

The existing Motiva user who already uses Motiva for wallpaper and playlists and who keeps many
desktop shortcuts and files. Single-user, Windows 10/11 desktop, one or more monitors.

## Confirmed product decisions (from the feature brief)

| ID | Decision | Status after technical research |
|---|---|---|
| PD-A1 | Independent per-monitor viewports | **Not feasible for native icons** — see MULTI_MONITOR_DESIGN §3 |
| PD-A2 | Connected multi-monitor viewport | Feasible only inside the shared desktop coordinate space; limited |
| PD-A3 | Hybrid switching without duplication | Depends on A1/A2; the non-duplication part is feasible |
| PD-B1 | Visual regions with labels and boundaries | Feasible (Motiva-drawn, behind icons) |
| PD-B2 | Smart groups, snapping, group movement | Feasible (group moves are batched native moves) |
| PD-B3 | Combined mode | Feasible only in the bounded-canvas model |

Where a decision cannot be met, `DECISIONS.md` records the limitation and the proposed alternative.
The concept is not silently changed.

## Success criteria for the whole feature

- Every shell item present before a mode switch is present after it, once, at a native position.
- Explorer restart, monitor unplug, and resolution change never lose a layout.
- Turning the feature off restores the user's original positions or a documented equivalent.
