# Occlusion benchmark

Python measures; `host/` is a small Qt program that runs the production
wallpaper classes without MainWindow, under the application name `MotivaBench`
(no Motiva settings, playlists or single-instance lock).

Needs: Python with `psutil pywin32 pandas matplotlib`, Qt and its MinGW.

```powershell
$env:PATH = "C:\Qt\Tools\mingw1510_64\bin;C:\Qt\Tools\Ninja;C:\Qt\Tools\CMake_64\bin;$env:PATH"
cmake -S scripts/bench/host -B out/bench-build -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64 -DCMAKE_BUILD_TYPE=Release
cmake --build out/bench-build
python scripts/bench/run_benchmarks.py --preflight
python scripts/bench/run_benchmarks.py --minimize-others
```

- Takes over the screen; leave mouse and keyboard alone. Quit Motiva from its tray first for clean
  system-wide numbers (the script never stops it).
- `--minimize-others` minimizes other windows and restores them afterwards (a watchdog process does it if the
  run is killed).
- Configurations: `baseline` = `MOTIVA_NO_OCCLUSION=1` and `MOTIVA_NO_REGION_CLIP=1`; `optimized` = neither.
  Same binary, so other code changes since the last commit are in both.
- `audible` sessions play the video at volume 1% (the decoder-keeps-running path); `--no-audible` skips them.
- Output in `out/bench-runs/<timestamp>/`: `raw_*.csv`, `summary.csv`, `comparison.csv/.md`, `report.json`,
  `status.json`, `environment.json`, `graphs/*.png`, host logs. `analyze.py <dir>` re-runs the analysis.
- If another application's window appears, the run stops early (exit 1). Contaminated intervals are listed in
  `report.json` and excluded from statistics and graphs. Do not open or click anything during a run.
- Exit status: 0 complete and wallpaper restored in every session, 1 failure, 2 preflight failure.

## Audit (2026-12-06)

`python scripts/bench/run_audit.py [dataset]` re-checks a finished run without measuring (creates `out/bench-runs/<ts>-audit/`):
raw-vs-summary validation, visible-CPU statistics, graph pixel checks, and probes of tracing tools, displays, power and
decoder path. Result for `20261206-132835`: data clean (12/12 sessions, nothing excluded); visible-mode CPU difference
(+17.7 pts muted) is inconclusive (3 reps/arm, p=0.39); display presentation, energy and multi-monitor not measured;
benchmark clip is `mpeg4` with CPU frames, so hardware H.264 decode is unverified. Details: that audit folder's `audit.md`.
Repeat run `20261206-140546` (muted, 6 reps/arm, Motiva stopped): visible CPU 75.1 vs 77.1 % (p=0.72), so the earlier visible-mode gap was noise; fully covered 45.5 -> 0.56 %.

## Four-area validation (2026-12-06)

`scripts/bench/validation/` (separate suite, reuses this framework): `t1_display.py` (pixel capture of uncover/restore),
`t2_h264.py` (H.264 + GPU engine counters), `t3_power.py` (RAPL package power via Windows Energy Meter, per-interval host-state check),
`run_validation.py` (minimizes other windows, runs one test, restores), `make_h264.py`, `analyze_validation.py`.
Results in `out/bench-runs/20261206-145145-validation/REPORT.md`: T1 partial (ETW/PresentMon blocked: not elevated), T2 pass (D3D11VA, VideoDecode engine 16-18 %, 0 when muted+covered),
T3 package power covered 3.1 W vs 11.8 W (RAPL, package only, one unexplained non-engagement run kept in `t3_runA_fixed_order/`), T4 blocked (one display).
