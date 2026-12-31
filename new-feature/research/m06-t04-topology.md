# M06-T04 topology drill and M01-T09 multi-monitor / DPI: runbook and evidence

**Status:** prepared, not executed. Written 2026-12-16 from branch `Claude/m06-t04-topology-d05ae2`.
**Scope:** read-only preparation. No display setting was changed, no desktop icon was touched, no
file other than this one was edited, nothing was committed or pushed.

## 1. Where the code and evidence live (read this first)

- The worktree base `11b6495` (`main`) has **no** `new-feature/` folder and **no** `scripts/src/workspace/`.
  The M01-M05 workspace code and the topology tests are on unmerged branches (see section 3).
  Sibling notes in the shared folder confirm this (m06-t01 and m06-t02 notes).
- The milestone docs are tracked on the M03 branches (`git ls-tree` on `658fa0d` lists `new-feature/`).
  This worktree's copy of `new-feature/research/` was created only by this task.
- Do **not** merge those branches into this worktree without the user's yes. Read them with
  `git show <branch>:<path>`.

## 2. Hardware state now (read-only, 2026-12-16)

| Check | Result | Source |
|---|---|---|
| Monitor count | 1 (`\\.\DISPLAY1`, primary) | PowerShell `Screen.AllScreens`, read-only |
| Per-monitor DPI and rect | `\\.\DISPLAY1` rect (0,0)-(1920,1080), DPI 120 = 125 % | Per-monitor-v2 read via `GetDpiForMonitor`, read-only |
| Logical bounds seen without DPI awareness | 1536x864 | `Screen.AllScreens`; this process is DPI-unaware, so the logical size is virtualised. Not a conflict. |

**Discrepancy to clear before any DPI step:** `PROGRESS.md` and `M02_SPATIAL_ENGINE.md` (2026-12-13)
say the scale was set to 150 % and "not yet restored to 125 %". `M03_VIEWPORT_SYSTEM.md` T07 (2026-12-14)
records 125 % as the "before" state, and today's read shows 125 %. The read-only check today confirms
125 %. Treat the 150 % note as superseded, but record that the restore was not logged.

## 3. Prior evidence (already observed; cite these, do not re-run)

| ID | Claim | Result | Where it is recorded |
|---|---|---|---|
| M03-T07 resolution | 1920x1080 to 1600x900 and back, `\\.\DISPLAY1` only | PASS (OS-level). App reaction not wired. | Commit `c8226ee` on `Claude/m03-t07-resolution-82a8fc`; text in `new-feature/milestones/M03_VIEWPORT_SYSTEM.md` T07 |
| M03-T07 DPI | 125 % to 100 % and back, via Settings UI | PASS (OS-level). App reaction not wired. | Commit `658fa0d` on `Claude/m03-t07-dpi-41a0c3` |
| M03-T07 unplug/replug | needs a second monitor | NOT RUN | `M03` T07 text; commit `9d338b3` |
| M03-T07 primary swap | needs a second monitor | NOT RUN | same |
| M03-T02 topology diff, 500 ms debounce | pure unit tests, injected screen lists | 14 test functions PASS (Qt 6.12.1, mingw1510, Release) | `M03` T02; branch `Claude/m03-t02-topology-61ca5f` |
| M02 DPI 150 % (read-only) | `LOGPIXELSX` 144, one monitor | Read only, flagged build started, no crash | `PROGRESS.md` "M02 DPI run at 150 %" (2026-12-13) |
| M01 T02 enumeration | 24 desktop items at 100 % (DPI 96) | PASS | `research/COMPATIBILITY_MATRIX.md`, `research/logs/poc-2026-12-12-T01-T03.log` (log on the M01 branch) |
| M01 T05 set position | snapped to grid | FAIL | `COMPATIBILITY_MATRIX.md`, `research/logs/poc-2026-12-12-T05-set-100-100.log` |

Note: `research/logs/` files named above are referenced by the milestone docs. They are not in this
worktree. Confirm the exact file in the M01 branch before citing it as a file.

## 4. What maps to what

- **M06-T04 "Topology drill"** (`M06_RELIABILITY_AND_RELEASE.md`): monitor add, remove, resolution, DPI,
  on available hardware. Covered by M03-T07 for resolution and DPI (PASS, OS level). Add, remove and
  primary swap need a second monitor.
- **M01-T09 "Multi-monitor and DPI" (E-05, E-06):** the spec condition is "if a second monitor or a
  scale other than 100 % exists". A scale other than 100 % now exists (125 %), so E-05 (DPI) is runnable
  in read-only form. E-06 (monitor origin across monitors) needs a second monitor. Any M01 T05/T06/T07
  write on the real desktop still needs approval (D-018).

## 5. Runbook (step by step)

Each step gives its approval class. "Approval" means: stop, ask the user in chat, wait for a clear yes.

- **R0. Preconditions.** User present. Desktop not in use for other work. Auto-arrange and align-to-grid
  states recorded (read-only). Approval: none for reading.
- **R1. Read-only topology snapshot (per-monitor DPI aware).** Run the read-only C# query in section 6.
  Record monitor ID, primary flag, rect, DPI, scale. Save output to `new-feature/research/logs/`
  (create only when the run is made). Approval: none (read-only, no setting change).
- **R2. Hardware-free unit tests (already PASS on record, 2026-12-14; no rerun needed).** `WorkspaceTopologyTests` 14 test functions, `WorkspaceViewportRecordsTests` 12, `WorkspaceModeTests` 8 (M03 milestone, Qt 6.12.1 mingw1510). Rerun only if the topology code changes. Build the topology test targets from the branch that holds them
  in a scratch build directory (not the worktree) and run `WorkspaceTopologyTests`,
  `WorkspaceViewportRecordsTests` and `WorkspaceModeTests`. Approval: none (no desktop writes). This
  proves the diff logic only, not the live `QGuiApplication::screens()` signal.
- **R3. Repeat resolution or DPI change on `\\.\DISPLAY1`.** Only if the user wants a repeat. Approval:
  explicit yes per change (D-018). Record the mode or scale before, change, wait a fixed interval, read,
  restore, read again, and record both reads.
- **R4. Second-monitor scenarios (add, remove, primary swap, E-06 origin).** Needs a second display
  physically connected by the user. Approval: the user plugs or unplugs the cable; Claude only reads.
  Changing the primary display is a display setting change: separate yes.
- **R5. Sleep and resume.** Needs the user to sleep and wake the PC. Approval: explicit yes, because
  sleep can drop unsaved work.
- **R6. Record results.** Update `M03_VIEWPORT_SYSTEM.md` T07, `M06_RELIABILITY_AND_RELEASE.md` T04,
  `PROGRESS.md`, and `COMPATIBILITY_MATRIX.md` (rows only with a log link). Each row: PASS, FAIL or NOT RUN
  with the reason. Approval: none for editing these notes on the branch that owns them.

## 6. Read-only topology query (for R1)

The script below only reads. It calls `SetProcessDpiAwarenessContext` for per-monitor-v2 and
`EnumDisplayMonitors`, `GetMonitorInfo`, `GetDpiForMonitor`. It writes nothing.

```powershell
# Read-only: lists monitors with per-monitor DPI. No display or icon change.
$src = @'
using System;
using System.Runtime.InteropServices;
using System.Collections.Generic;
public static class MonReadOnly {
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr v);
  [DllImport("user32.dll")] static extern bool EnumDisplayMonitors(IntPtr hdc, IntPtr clip, MonProc cb, IntPtr data);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] static extern bool GetMonitorInfo(IntPtr hMon, ref MIEX mi);
  [DllImport("shcore.dll")] static extern int GetDpiForMonitor(IntPtr hMon, int type, out uint dx, out uint dy);
  delegate bool MonProc(IntPtr h, IntPtr hdc, ref RECT r, IntPtr d);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L,T,R,B; }
  [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)] public struct MIEX { public int cbSize; public RECT rcMonitor; public RECT rcWork; public uint dwFlags; [MarshalAs(UnmanagedType.ByValTStr, SizeConst=32)] public string szDevice; }
  public static List<string> Read() {
    SetProcessDpiAwarenessContext(new IntPtr(-4)); // per-monitor v2, read-only
    var outl = new List<string>();
    EnumDisplayMonitors(IntPtr.Zero, IntPtr.Zero, delegate(IntPtr h, IntPtr hdc, ref RECT r, IntPtr d) {
      var mi = new MIEX(); mi.cbSize = Marshal.SizeOf(typeof(MIEX));
      GetMonitorInfo(h, ref mi);
      uint dx, dy; GetDpiForMonitor(h, 0, out dx, out dy);
      outl.Add(string.Format("{0} primary={1} rect=({2},{3})-({4},{5}) size={6}x{7} dpi={8} scale={9}%",
        mi.szDevice, (mi.dwFlags & 1)!=0, mi.rcMonitor.L, mi.rcMonitor.T, mi.rcMonitor.R, mi.rcMonitor.B,
        mi.rcMonitor.R-mi.rcMonitor.L, mi.rcMonitor.B-mi.rcMonitor.T, dx, Math.Round(dx*100.0/96)));
      return true; }, IntPtr.Zero);
    return outl;
  }
}
'@
Add-Type -TypeDefinition $src -Language CSharp
[MonReadOnly]::Read()
```

Result on 2026-12-16 (one run, read-only): `\\.\DISPLAY1 primary=True rect=(0,0)-(1920,1080) size=1920x1080 dpi=120 scale=125%`.

## 7. NOT RUN rows (with reasons)

| Scenario | Task | Status | Reason |
|---|---|---|---|
| Monitor add | M06-T04, M03-T07 | NOT RUN | Needs a second monitor. Only one connected. |
| Monitor unplug / replug | M06-T04, M03-T07 | NOT RUN | Needs a second monitor to keep the desktop usable. |
| Primary swap | M06-T04, M03-T07 | NOT RUN | Needs a second monitor. Changing primary is a display setting change (needs a yes). |
| E-06 monitor origin across monitors | M01-T09 | NOT RUN | Needs a second monitor. |
| Sleep / resume topology | M06-T04 | NOT RUN | Needs the user to sleep the PC. Needs explicit yes. |
| App reaction to `QGuiApplication::screens()` / `WM_DPICHANGED` | M03-T02 Qt glue | NOT RUN | Qt glue not wired on any branch (per M03 T02/T07 text). Topology signal not measured live. |
| 500 ms debounce measured on hardware | M03-T02 | NOT RUN | Needs the glue above and a real event. |
| M01-T05/T06/T07 writes (set, restart, off-screen) | M01 | NOT RUN here | Real-desktop writes need approval (D-018). Out of scope for this task. |
| 100 % scale read on this machine | M01-T09 E-05 | NOT RUN | Scale is 125 %. A read at 100 % would require a display setting change (needs a yes). |

## 8. Open items for the user

1. Confirm the scale is 125 % (the 150 % note in PROGRESS is not closed).
2. Decide whether a repeat of the resolution or DPI change is wanted (R3). It is optional: M03-T07 already has PASS for both at OS level.
3. Decide whether a second monitor will be connected for R4. Without it, M06-T04 and E-06 stay NOT RUN.
4. Approve (or refuse) R5 sleep and resume.

No live step was run in this session. Nothing in the worktree was committed.
