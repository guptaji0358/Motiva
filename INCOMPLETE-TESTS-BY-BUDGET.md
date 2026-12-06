# Motiva: deferred tests (register)

Created 2026-12-06. Companion report: `out/bench-runs/20261206-all-feasible/FINAL_READINESS_REPORT.md`
(supersedes `out/bench-runs/20261206-185034-final-readiness/FINAL_READINESS_REPORT.md`, which is kept unchanged).
Only tests that this laptop (one 1920x1080 panel, Intel UHD, Windows 11 Home, no admin shell) cannot do are listed.
Everything else was run or already existed; see the report section "Completed on this laptop".

## How to resume (for Claude)

1. Read this file; ask the user which resource is now available (`R1` second display, `R2` second PC, ...).
2. Run the entry's **Preflight**; stop if it fails.
3. Run the entry's **Command** through `scripts/bench/validation/final/run_safe.py` (it minimizes user windows and verifies restoration).
   Use a NEW run folder `out/bench-runs/<yyyymmdd>-<name>/` and `export MOTIVA_FINAL_DIR=<that folder>`. Never write into old run folders.
4. Judge against **Pass criteria**, then append a dated section to the latest `FINAL_READINESS_REPORT.md` and change the entry's status below.
   Nothing here needs preparation repeated: the harness, clip, portable bundle and self-tests already exist.

Common prerequisites on this laptop: Python 3.13 with `psutil pywin32 pillow numpy`; Qt 6.12.1 at `C:\Qt`;
`out/bench-build/MotivaBenchHost.exe` (built, 2026-12-05); clip `out/bench-runs/20261206-145145-validation/media/h264_1080p30.mp4`.
Set `PATH` to include `C:\Qt\Tools\mingw1510_64\bin`. No Motiva.exe / MotivaBenchHost.exe may be running.

---

## D1. Physical multi-monitor validation (scenarios S01-S10)

- **Status:** deferred. **Release need:** mandatory for any multi-monitor claim; optional for a single-monitor-only release.
- **Why not here:** only one display. The harness gate (`mm_common.py`) refuses fewer than 2 active, non-overlapping, non-virtual displays.
  Simulated geometry self-tests exist and passed; they prove only that the harness logic works, not Motiva's behaviour.
  A free virtual-display (indirect display) driver was considered and **not** used: it needs a third-party driver download and
  install, the harness rejects virtual displays on purpose, and it could not prove physical behaviour.
- **Resource (R1):** any second physical monitor or TV (HDMI/DisplayPort/USB-C, any resolution; a different resolution or scale from the
  built-in panel is a bonus for the mixed-DPI case). Windows set to **Extend**. AC power.
- **Preparation done:** harness `scripts/bench/validation/multimon/` (`mm_validate.py`, `mm_scenarios.py`, `mm_capture.py`, `mm_common.py`,
  `make_sync_clip.py`, `mm_selftest.py`); barcode clip decoding 1200/1200; 10 scenarios (31 steps) defined; procedure in
  `out/bench-runs/20261206-183749-multimon-validation/MULTI_MONITOR_VALIDATION.md` section 4.
- **Resume:**
  ```powershell
  python scripts/bench/validation/multimon/mm_validate.py --preflight          # must exit 0
  $run = "out/bench-runs/<date>-multimon-physical"; mkdir $run; $env:MOTIVA_FINAL_DIR = (Resolve-Path $run)
  python scripts/bench/validation/multimon/make_sync_clip.py "$run/sync_clip_barcode.mp4"
  python scripts/bench/validation/multimon/mm_validate.py --selftest --out $run
  python scripts/bench/validation/final/run_safe.py -- (Resolve-Path scripts/bench/validation/multimon/mm_validate.py) --run --video "$run/sync_clip_barcode.mp4" --out $run
  ```
  Do not touch mouse or keyboard (about 5 min). Re-run failed scenarios with `--only S05` etc. Watch both screens and screenshot any flicker.
- **Evidence:** `mm_results.json`, `mm_samples.jsonl`, `mm_config.json`, `mm_host.log`, run_safe result JSON (`restore_clean`, `leftover_processes` empty).
- **Pass criteria:** host covered count and mode match expectation in every step (empty `violations`); the visible monitor always shows at
  least 15 distinct frames/s, no black, no backwards frames; D1-D2 frame index within 2 frames in at least 95 % of pairs; no black/other
  frames right after uncover. Expected design behaviour to confirm: one shared decoder, suspended only when all surfaces are covered.
- **Not obtainable even with R1:** per-monitor presentation counts and per-monitor GPU/CPU (no telemetry); say so in the report.

## D2. Independent-machine test of the shipped build

- **Status:** deferred. **Release need:** mandatory before a wider (non-single-machine) release claim.
- **Why not here:** every measurement is on this one laptop (Intel UHD, one CPU, one driver set). Also `out/release/MotivaSetup.exe`
  and `out/deployment/Motiva.exe` are dated 2026-11-12 and do not contain the occlusion work; a fresh installer needs a build and
  deploy, which this task excluded ("no deployment").
- **Resource (R2):** a second Windows 10/11 PC, ideally different GPU vendor (NVIDIA or AMD), ideally without Qt installed; also covers
  "another GPU's H.264 decode path" and a hybrid-graphics laptop if available.
- **Preparation done:**
  - `scripts/bench/validation/complete/make_portable_bundle.py` built `out/portable-bench/` (217 MB: host exe, Qt runtime, harness,
    1080p H.264 clip). Smoke test: host starts and reports `ready` with PATH limited to System32, so it is self-contained.
  - `check_deps.py`: scratch-built Motiva.exe, MotivaBrowserHost.exe, MotivaShell.dll have no unresolved DLLs; Deploy.ps1 names every
    needed runtime and plugin (result `out/bench-runs/20261206-all-feasible/deps_check.json`).
  - Scratch app build passes (`out/regression-20261206/app/`); 239/239 unit tests pass.
- **Resume:**
  1. Copy `out/portable-bench` to the other PC; install Python 3.11+ and `pip install psutil pywin32 pillow numpy`.
  2. There: `set MOTIVA_FINAL_DIR=<new folder>` then `python scripts\bench\validation\final\run_safe.py -- <abs>\scripts\bench\validation\complete\burst_occlusion.py --video <abs>\media\h264_1080p30.mp4`,
     and the same with `real_app_cover.py` and `crash_recovery.py` (all in `scripts/bench/validation/complete/`), plus `t2_h264.py` for the GPU engine counters.
  3. For the real product: build the installer with `scripts/deploy/Deploy.ps1` (user decision, outside this register), install it on the
     second PC, and run Motiva.exe: wallpaper attaches, plays, pauses under a maximized window, resumes, exits cleanly, restart works.
- **Evidence:** per-script result JSON and host logs; `run_safe` restore verdict; screenshot of the wallpaper on the other PC.
- **Pass criteria:** burst script `ALL PASS`; real-app cover 6/6; crash recovery: desktop not black, explorer.exe unchanged; H.264 decode shows
  a hardware engine (not CPU) and VideoDecode drops to about 0 when muted and covered; installer runs on a clean profile.

## D3. Panel scan-out level seamlessness

- **Status:** deferred. **Release need:** optional (nice-to-have claim; the app-level and compositor-level evidence is already verified).
- **Why not here:** DXGI Present events are application calls; scan-out needs a camera or sensor watching the panel.
- **Resource:** a phone or camera with 120/240 fps slow-motion pointed at the screen during cover/uncover, or a photodiode with an oscilloscope.
- **Preparation done:** ETW alignment (`scripts/bench/validation/readiness/etw_align.py`) and the 20-trial pixel capture give app and compositor evidence.
  The barcode clip (`make_sync_clip.py`) lets a slow-motion video be decoded frame by frame.
- **Resume:** film the panel while `real_app_cover.py` or `burst_occlusion.py` runs (via run_safe); extract frames; decode the barcode.
- **Pass criteria:** no frame in the video is black or older than the pre-cover frame index right after uncover; frame index advances monotonically.

## D4. Battery power / total-system power

- **Status:** deferred. **Release need:** optional (needed only if a battery-life claim is made; current docs say package power only).
- **Why not here:** the laptop was on AC (BatteryStatus 2) and an agent cannot unplug it; the RAPL counter is CPU package only.
- **Resource:** no purchase: the user unplugs AC for about 30 min (free alternative), or a wall power meter (R3) for total-system power.
- **Preparation done:** `scripts/bench/validation/final/t3_final.py` (counterbalanced RAPL energy, interval validity rules, engagement assertion).
- **Resume:** unplug, then run `t3_final.py` through run_safe in a new folder; separately record `Win32_Battery`/`powercfg /batteryreport` drain.
  The script's AC assumption (report section 5) must be reviewed first: confirm it does not abort on DC.
- **Pass criteria:** optimized covered package power at least 50 % below baseline covered on DC; optimized visible within the CI of baseline visible.

## D5. Locked screen, fast user switching, Remote Desktop

- **Status:** deferred. **Release need:** optional.
- **Why not here:** locking and unlocking needs the user's password and ends the harness session; Windows 11 Home cannot host RDP; RDP needs a
  second machine as client.
- **Resource:** the user present to lock/unlock (free), a second PC (R2) or Windows Pro for RDP.
- **Preparation done:** `burst_occlusion.py` and `real_app_cover.py` report host `covered`/`playbackMode` and need no desktop interaction beyond cover windows.
- **Resume:** start MotivaBenchHost with the clip (any harness script keeps it up), lock via Win+L, wait 20 s, unlock, then compare host log
  `[Occlusion]` lines and frame advancement. Behaviour on lock is undefined until measured; record, do not assume.
- **Pass criteria:** after unlock the wallpaper plays again within about 2 s with no black frame; no host crash or leftover process.

## D6. Run A anomaly root cause

- **Status:** open, historical. **Release need:** optional now (see report section 3; a harness-side explanation is documented but the old harness is lost).
- **Why not complete:** the exact Run A harness version was never saved. It can only be closed by an unexplained recurrence, or by reconstructing it.
- **Resume:** add `topmost_probe.py` and the topmost-retry logic of `burst_occlusion.py` to any future benchmark and record the cover's topmost flag and z-index per session.
- **Pass criteria:** zero sessions where a verified-topmost, visible full cover is not detected by the host.
