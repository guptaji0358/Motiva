# M06-T03 scale test: 500 and 5,000 synthetic items

Run on 2026-12-16 against commit `8ee0a2b` (workspace sources are identical at `adc7496`).
The desktop was not read or written. The feature stays default-off. **Budgets below are a proposal and are
not agreed yet.**

## Summary

- Snapshot and batch write+verify work at 5,000 items on a real Explorer list view of a temp folder.
  All 15,000 writes in each full run read back correctly (`Ok`).
- A batch of 5,000 moves took about **1.7-1.8 s**; 500 moves took about **0.16-0.51 s**.
- `ShellWorker`'s blocking call pattern **freezes the calling thread for the whole snapshot**: median
  0.69 s and 2.23 s at 5,000 items in the two runs. The same work as a queued call left the caller's event
  loop at its 10-11 ms tick. A UI must not call `ShellWorker::snapshot()` synchronously.
- **Defect found and fixed:** `IconInteractionBridge::observe()` had a use-after-free that crashed at 5,000 items
  (see finding 1). The fix is in the same uncommitted change set as this report.

## What is measured against what

| Question from T03 | How it was measured | What it does **not** tell us |
|---|---|---|
| Snapshot time | Real: production `NativeDesktopPort::snapshot()`, cross-process COM to a SysListView32 Explorer view of a temp folder | Time against `explorer.exe`'s actual desktop view |
| Batch time | Real: production `NativeIconPositionController` + `NativeDesktopPort`, same view, every write verified. Also against a fake port to isolate controller cost (~1 ms per 5,000) | Time on the desktop, including on-screen repaint. The app has no wired write path (`ShellWorker` is read-only) and desktop writes need approval (D-018) |
| UI responsiveness, caller side | Longest gap of a 10 ms timer on the main thread while a real snapshot runs, blocking vs queued | Motiva's actual UI. There is no workspace UI wired to item data, so this is a **proxy** |
| UI responsiveness, Explorer side | Longest wait for the hosting process to answer `WM_NULL` during snapshot and batch | How the real taskbar/desktop feels. The host is our own idle process with an off-screen window: a **proxy** |
| Reconcile, model build, placement | Pure code on synthetic in-memory data. **Can only be measured this way**; no shell is involved | n/a |
| Layout save/load, recovery | Production code on real files in a temp folder | A slower disk, or a synced/OneDrive profile folder |

## Results

Two complete runs back to back (A at 20:36, B at 20:37 IST), same binary. Cells are **median ms**; the number
of repetitions is in brackets. Sibling build/test sessions were running on the machine (CPU load 25-50 % at
the run boundaries), so treat A as closer to an unloaded machine and B as "busy laptop".

### Shell path (real Explorer view, temp folder)

| Measurement | 500, run A | 500, run B | 5,000, run A | 5,000, run B |
|---|---:|---:|---:|---:|
| Snapshot, first call [1] | 46 | 79 | 351 | 604 |
| Snapshot, warm [15 / 5] | 36 | 121 | 366 | 1,021 |
| Snapshot, warm, slowest | 43 | 248 | 393 | 1,132 |
| Batch write+verify, all items [7 / 3] | 159 | 511 | 1,696 | 1,826 |
| Batch write+verify, slowest | 229 | 688 | 1,852 | 3,856 |

### UI responsiveness (proxies)

| Measurement | 500, run A | 500, run B | 5,000, run A | 5,000, run B |
|---|---:|---:|---:|---:|
| Caller main thread, blocking snapshot [3] | 60 | 200 | 686 | 2,231 |
| Caller main thread, blocking, worst | 64 | 215 | 988 | 2,389 |
| Caller main thread, queued snapshot [3] | 11 | 11 | 11 | 12 |
| Caller main thread, queued, worst | 11 | 11 | 12 | 17 |
| Host max stall during a snapshot | 0.2 | 0.5 | 0.3 | 0.8 |
| Host max stall during a batch | 0.3 | 1.8 | 2.1 | 1.8 |
| Host max stall during a batch, worst | 0.5 | 17 | **452** | **955** |

The host stayed responsive in the typical batch (writes are one COM call per item, so messages are served in
between), but each full run had one 5,000-item batch where it was unresponsive for 0.45-0.95 s. Cause not
investigated. Idle baseline was about 1 ms.

### Pure code and layout files

| Measurement [runs at 500 / 5,000] | 500, run A | 500, run B | 5,000, run A | 5,000, run B |
|---|---:|---:|---:|---:|
| Identity keys [25 / 7] | 1.0 | 0.8 | 6.7 | 9.5 |
| Model build, `applySnapshot` [25 / 7] | 1.3 | 1.3 | 73 | 84 |
| Reconcile, every item diverged [25 / 7] | 0.6 | 0.8 | 6.6 | 8.4 |
| Batch against **fake** port [25 / 7] | 0.15 | 0.14 | 1.2 | 0.8 |
| Place all items, spiral engine [5 / 5] | 0.8 | 1.4 | 52 | 56 |
| Layout serialize [25 / 7] | 2.7 | 2.7 | 19 | 20 |
| Layout parse + checksum [25 / 7] | 2.9 | 1.3 | 13 | 14 |
| Layout save to disk [25 / 7] | 6.9 | 4.1 | 19 | 21 |
| Layout load from disk [25 / 7] | 3.3 | 1.6 | 13 | 15 |
| Recovery save: verify + backup + last-known-good [25 / 7] | 25 | 21 | 49 | 65 |
| Recovery load [25 / 7] | 1.7 | 2.5 | 13 | 18 |

Layout file size: 46 KB at 500 items, 465 KB at 5,000.

### Run C, after the bridge fix

A third full run after fixing finding 1 completed both sizes, bridge included: `observe()` with every item moved
took **0.6 ms at 500 and 9.5 ms at 5,000** (medians). It was a slower run for the shell path: warm snapshot
230 ms / 1.05 s, batch 284 ms / **3.68 s** (slowest 4.06 s), blocking caller stall 160 ms / 1.35 s, queued 11 ms / 11 ms,
worst host stall during a 5,000 batch 1.01 s. All writes verified.

## Machine

| | |
|---|---|
| Model | Lenovo 83ER (laptop) |
| CPU | Intel Core i5-12450H, 8 cores / 12 threads |
| RAM | 15.7 GB |
| Disk | WD PC SN5000S 512 GB NVMe SSD (both `%TEMP%` and the repo) |
| OS | Windows 11 Home Single Language, 10.0.26300 |
| Power | Balanced plan |
| Antivirus | Microsoft Defender, real-time protection on |
| Toolchain | Qt 6.12.1, MinGW GCC 15.1.0, CMake `Release` (`-O3`), Ninja |

## Proposed budgets (need the user's agreement)

Set at roughly 1.5-2x the slower run's median, so a busy laptop passes and a real regression does not.
500 items is proposed as the **supported** size and 5,000 as a **stress** size that must complete but may be slow.

| Operation | 500 items (supported) | 5,000 items (stress) | Worst median observed (500 / 5,000) |
|---|---:|---:|---:|
| Warm snapshot, off the UI thread | 250 ms | 2 s | 121 ms / 1.02 s |
| Batch write+verify of all items | 1 s | 4 s | 511 ms / 1.83 s |
| Reconcile, all diverged | 5 ms | 25 ms | 0.8 ms / 8.4 ms |
| Model build from a layout | 10 ms | 200 ms | 1.3 ms / 84 ms |
| Layout load from disk | 25 ms | 50 ms | 3.3 ms / 15 ms |
| Recovery save | 75 ms | 150 ms | 25 ms / 65 ms |
| UI-thread stall caused by the workspace | 50 ms | 50 ms | 11 ms / 12 ms queued; 200 ms / 2.23 s blocking |

The last row can only be met if shell calls are queued. With the current blocking call it fails at both sizes.
Run C (above) stays inside these medians, but with little room: 230 ms against the 250 ms snapshot budget and
3.68 s against the 4 s batch budget. Consider that when agreeing them.
These are single-machine numbers; they should not become automated pass/fail gates on other hardware.

## Findings (1 is fixed; 2 and 3 are open)

1. **Fixed 2026-12-16. Use-after-free, `scripts/src/workspace/organization/IconInteractionBridge.cpp`, `observe()`.**
   The loop `for (const WorkspaceItem& item : m_model.items())` stored `&item` in `byKey`, but `items()` returns a
   vector by value that was destroyed when the loop ended. At 5,000 items this crashed (0xC0000005) in 3 of 3 runs.
   The fix hoists the vector into a local that outlives `byKey`. Verified: the full benchmark passes at 5,000 and all
   24 `Workspace*Tests` suites in `scripts/tests` pass. At small sizes the bug did not crash, so the unit tests never
   caught it; the benchmark at 5,000 is what exercises it.
2. **`ShellWorker::snapshot()` uses `Qt::BlockingQueuedConnection`.** Fine off the UI thread; on it, it freezes the UI
   for the full snapshot time.
3. **Two quadratic paths**, not urgent at 500: `WorkspaceModel::addItem` scans all items for a duplicate key (model
   build grows ~60x for 10x the items), and `NativeDesktopPort::findCached` is a linear search run twice per write.

## Reproduce

```powershell
pwsh scripts/tests/scale-bench/run.ps1
```

Builds into `%TEMP%\motiva-scale-bench-build` and runs both sizes in about 1-2 minutes. Options: `--sizes 500,5000`,
`--no-shell`, `--no-pure`.
The benchmark is a standalone CMake project; no existing CMake file was changed.

How the shell part stays off the desktop: it creates N empty `.txt` files in a `QTemporaryDir`, a child process
hosts an `IExplorerBrowser` on that folder in an off-screen window and marshals its `IFolderView` back, and the
benchmark injects that view into `NativeDesktopPort` (which looks up the desktop only when it has no view). It
aborts if the injected view is ever dropped. `FWF_DESKTOP` is set because it selects the classic list view the
desktop uses; the default view returns `E_NOTIMPL` from `GetItemPosition`.

## Limits of this test

- One machine, one display, two full runs. No statistical claims beyond the spread shown.
- Items are empty local `.txt` files: no `.lnk` targets, thumbnails, network or cloud-placeholder files.
- The view is off-screen, so visible repaint cost is excluded and real desktop batches may be slower.
- Explorer restart, sleep/resume and long soak are other M06 tasks and are not covered.
