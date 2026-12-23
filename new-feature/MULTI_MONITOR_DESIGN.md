# Multi-monitor design

## 1. What is verified

- **[V]** Motiva already runs one wallpaper window per monitor (`WallpaperManager`), attaches each to
  its monitor's desktop, and uses DPI-aware scaling in `DesktopScaling.h` for the Preview.
- **[V]** Multi-monitor was never tested on the reporting machine (`known-issues.md`).
- **[A]** The shell desktop is one shared view spanning the virtual screen. Every monitor shows that
  same view. This is the key constraint (see §3).

## 2. Three layers that must not be confused

1. **Ambient layer (Motiva-owned pixels):** per-monitor wallpaper windows. *Can* differ per monitor
   and can show different parts of a Motiva workspace (regions, backgrounds, labels). Feasible.
2. **Shell layer (native icons):** one desktop view. Each icon has one position. Feasible only as a
   single shared layout.
3. **Viewport state (Motiva model):** per-monitor "which part of the workspace" record. Feasible as
   data; only meaningful for layer 1, and for layer 2 only if the shell canvas is bounded (§3).

## 3. Consequences for the three modes

### Independent viewport mode (PD-A1)
- Layer 1: each monitor shows a different region. **Feasible.**
- Layer 2: icons on monitor 2 cannot differ from icons on monitor 1, because they are the same shell
  items on one desktop view. Two monitors cannot both show "region A" and "region B" of native icons at
  the same time.
- **Verdict: not feasible for native icons.** Documented limitation. Alternative: monitors independent
  for the ambient layer and regions/labels only, with the native icon layout a single shared layout
  (the "shared icons, independent backgrounds" mode). Accepted as D-012 by the user on 2026-12-23 (see DECISIONS.md).

### Connected viewport mode (PD-A2)
- Monitors form one continuous rectangle of the shell virtual desktop. Positions in that rectangle are
  native and shared. **Feasible** within the shell's virtual desktop rectangle, which is bounded by the
  monitor arrangement.
- Connected mode does not create a larger canvas unless off-screen positions are proven (E-04). Without
  that proof, "connected" equals "arrangement of the real desktop across monitors".

### Hybrid mode (PD-A3)
- Switching between the two must not duplicate or lose icons. Icons are shell items, so switching only
  changes ambient rendering and the viewport records. Feasible **if** the switch never writes icon
  positions except through the reconciler (one write path).
- Switching from independent to connected: the shared native layout is kept; the ambient layer is
  rejoined. No position writes are needed except when the bounded rectangle changes.

## 4. Topology handling

| Event | Behaviour |
|---|---|
| Monitor added | Ambient window created (existing). Viewport record created at default (primary's region). No native write. |
| Monitor removed | Ambient window destroyed (existing). Viewport record kept but inactive. Native icons on the removed monitor's area: shell moves them (Windows behaviour). Motiva reconciles on next start and marks items `unknown` if they moved. |
| Primary changed | Recompute origin. Layout stored with `desktopMetricsAtSave`; reconcile applies offset only if user approves. |
| Resolution change | Debounce 500 ms (to measure). Recompute coordinate mapping. Do **not** re-write icons unless the user has enabled "apply on change". |
| DPI change | Store DPI per monitor. Re-derive shell px from workspace units. Verify after write (E-05). |
| Sleep/resume | Treat as topology change. |

## 5. Duplicate display names

- Monitor IDs use device path/name plus EDID-derived serial where available. If two monitors have
  identical IDs (identical models with no serial), fall back to device name + order, and warn in the
  UI that mapping may swap after a hardware change. Risk R-07.

## 6. Open questions

- O-MON-1: Do shell coordinates for a second monitor placed left of the primary have negative x? (E-06)
- O-MON-2: Do icons placed on a monitor that is later disconnected reappear on the primary? (Expected:
  yes, Windows moves them. To verify.)
- O-MON-3: Does Explorer's virtual desktop origin change when the primary monitor is changed? (E-06)
