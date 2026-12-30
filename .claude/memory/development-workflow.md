# Development workflow

## Build (dev)

```bash
cmake -S . -B out/build -G Ninja -DCMAKE_PREFIX_PATH="C:/Qt/6.12.0/mingw_64" -DCMAKE_BUILD_TYPE=Release
cmake --build out/build
```

- Use the Qt-bundled MinGW (`C:\Qt\Tools\mingw1310_64\bin`), put it first on PATH.
- LIAS automations find Qt through `_common.py` (`qt_root`/`qt_env`): env `MOTIVA_QT_ROOT` or `QT_ROOT`, else
  `C:\Qt`; they add MinGW, the kit, CMake and Ninja to PATH. Do not hardcode Qt paths.
- After moving the project folder, `out/build` must be reconfigured (`cmake --fresh ...`). Done 2026-11-26
  (Release, clean rebuild plus `--target MotivaLauncher`, both succeeded; not deployed or launched).
- `build-and-deploy.bat` does: `taskkill /F /IM Motiva.exe`, picks the newest Qt kit, then
  `cmake --build out/build --target deploy` (rebuilds `out/deployment` with that Qt's windeployqt;
  edited 2026-12-06, not yet run end to end). Copying only the exe left stale 6.12.0 plugins after the
  6.12.1 switch: `QSQLITE` failed to load, Motiva fell back to an in-memory library and moved the real
  `.mtv` aside as `MotivaLibrary.unreadable-*.mtv`, so no playlist could be saved (verified in `%TEMP%\Motiva.log`).
- Kill a running `Motiva.exe` before rebuilding; the running exe locks the
  output. Git Bash form: `taskkill //F //IM Motiva.exe`.
- Clean deployment: `scripts/deploy/Deploy.ps1` (needs Release build with
  `MotivaLauncher`); installer: `scripts/installer/build-installer.ps1` -> `out/release/MotivaSetup.exe`.
- `build-installer.ps1 [-BuildDir d] [-OutputDir d]` never kills processes (refuses, exit 2); non-default dirs deploy to
  `<OutputDir>\deployment`. The CMake `deploy` target recreates `out/deployment`; it first runs
  `scripts/deploy/AssertNotRunning.ps1`, which aborts if any `Motiva.exe` runs (name only, never kills; the default
  installer path inherits this; direct `Deploy.ps1` runs are unguarded). Added 2026-11-27, not yet run.
- `Deploy.ps1` fails on an incomplete tree (its list must follow Qt module changes) and skips `extension/tests`.
- `Deploy.ps1` requires `third_party/rclone/rclone.exe` (see that folder's `README.txt`): if missing it throws before
  removing the old output, so the `deploy` target and installer build fail. The plain build only warns. Added
  2026-11-27, not yet run.
- `MotivaLauncher` must stay fully static; whatever starts the deployed app (browser host included) uses the root
  launcher, not `resources/bin/Motiva.exe`.

## Build caveats

- An earlier repo location was under OneDrive (the current `D:\Apps\...` path is outside the user's OneDrive
  folder, checked 2026-11-27). There, sync locks on fresh `out/build/` files can make
  windres/`cc1.exe` fail silently. Retry, or `rm -rf build` and reconfigure,
  before debugging source (see history log 04).
- Qt6OpenGL.dll and Qt6OpenGLWidgets.dll must be deployed (`resources/Qt/`).

## Run and observe

- Run `out/build/Motiva.exe` (or `deployment\...\Motiva.exe`).
- Read `%TEMP%\Motiva.log` first when diagnosing desktop attach. Startup lines
  include `[Discover]`, `[Shell]`, `[Verify]`, `[Hierarchy]`, `[IPC]`, `[Lifecycle]`.
- Second launch (`out/build/Motiva.exe` while running) triggers recovery via IPC,
  a handy way to re-attach without UI automation.
- Test processes launched from the Claude desktop session are MSIX-virtualised:
  `%APPDATA%`/HKCU writes land in the package overlay. To test real storage,
  launch outside the package through WMI (`Win32_Process.Create`, with
  `ShowWindow=1`).

## Verification style used in this repo

The app build runs no tests; opt-in tests are listed below. Other verification has been:
- out-of-tree harnesses (QtTest-style, offscreen grab of pages/themes, COM
  harness with fake `IShellItemArray`, native-messaging stand-in in Python);
- live runs and log inspection (Explorer restart cycles, `taskkill /F`);
- `grab()`/`grabFramebuffer()` screenshots of GL pages.
Record in memory what was verified and what was not (see [[known-issues]]).

## Opt-in tests

`scripts/tests/` is a standalone CMake project: `cmake -S scripts/tests -B <dir> -G Ninja
-DCMAKE_PREFIX_PATH=<Qt kit>`, build, run each exe (on Windows pass `-o <winpath>,txt` to see output; stdout
is empty under msys). Latest recorded run (2026-11-27 after dead-code removal, LIAS `motiva-regression`, [[lias]]):
190 passed, 0 failed, 0 skipped; `VdWindowTests` not run (its count below is from 2026-11-26).

| Exe | Passed | Notes |
|---|---|---|
| `BinaryRainTests` | 26 | config, QSettings INI persistence, engine, frame pool |
| `WebMediaNameTests` | 29 | web-cache file names (added 2026-11-27) |
| `DesktopScalingTests` | 11 | Core/Test only |
| `VdDesktopTests` | 14 | pure Virtual Desktop logic |
| `VideoPlayerRainTests` | 22 | needs Multimedia; `QT_QPA_PLATFORM=offscreen` |
| `PerfIntelligenceTests` | 88 | needs Network, Python + `cryptography` |
| `VdWindowTests` | 5 | GUI: real desktop + OpenGL, links app sources |
| `PlaylistShuffleTests` | 17 | Shuffle Mode (added 2026-11-27, run alone; not in the total above or the LIAS `motiva-regression` run unless it picks up new targets) |

With `-DMOTIVA_ENABLE_RUST=ON` there are also `NativeBridgeTests` (7 passed) and `NativeAbiCheck
<dll>` (plain C, passed), plus `cargo test` (3 passed), run 2026-11-27; not in the totals above or in
LIAS runs. LIAS `deploy-local` does not copy `motiva_native.dll`.

`BackupHashTests` (`Sha256` and `LocalBackupProvider`): 12 passed, run alone 2026-11-27, not in the totals.

Not covered: Settings UI, preview UI, desktop attach, real CPU/GPU cost. Browser extension:
`node --test scripts/extension/tests`. Qt kit is `C:\Qt\6.12.0\mingw_64` (`D:\Apps\Qt6` is gone).

## Do not

- Do not inject keystrokes or synthetic input to test shortcuts; the user's PC is
  in use (CLAUDE history, 2026-10-05).
- Do not run a tight loop of Explorer restarts; space them and wait for the
  previous `TaskbarCreated` log line.
- Do not reintroduce the 0x052C spawn-message loop on the hot path (see [[decisions]]).

## Editing rules for this repo (from the history)

- Use the Assets feature folders; never add placeholder folders.
- Theme and colors come from `Theme`/tokens; do not hard-code colours in new UI.
- GL UI: a delegate must clip with `Qt::IntersectClip`; `GlItemView`
  clears hidden rows on structural change, so the owner re-applies its filter.
- `slots` is a Qt macro; do not use it as a variable name.
- `open()` in the library must `finish()` every query before a migration.
- Log writes must seek to EOF before each write (two processes share the log).

## Memory maintenance

Update the relevant file under `.claude/memory/` in the same task as any
code change that alters behaviour, layout, or a verified/unverified status.
Keep every file under 200 lines; see [[index]].

## Qt moved to E: (2026-12-29)

User moved Qt from `D:\Library\Qt6` to `E:\sdktest\Qt6` (removable drive). User env var `QT_ROOT=E:\sdktest\Qt6` set;
`build-and-deploy.bat` defaults to it. **Motiva cannot build from it yet**: E: holds only `6.12.0\msvc2022_64`, with no
Qt Multimedia, so the app cannot link yet. **Toolchain is now MSVC** (user decision): VS C++ tools with their CMake and
Ninja; `build-and-deploy.bat`, `Deploy.ps1` and CMake are adapted. 31 test targets built with cl 19.52: 605 passed, 0 failed.
Untested: app link, deploy, the bat past its Multimedia check. LIAS build automations still assume MinGW.
`out/build` still caches D: (the bat deletes a stale cache itself). Older `C:\Qt` paths below are historical.

## Qt location now (2026-12-30)

`E:\sdktest\Qt6` is gone. Qt is at `E:\Tools\Frameworks\Qt` (`6.12.1\msvc2022_64`, with Qt Multimedia; CMake, Ninja
and Qt Creator under `Tools`). `build-and-deploy.bat` defaults to it. The user env var `QT_ROOT` still says
`E:\sdktest\Qt6` and overrides that default until changed. The section above is historical.
MSVC app link verified (scratch build): `app.manifest` is a CMake source on MSVC, rc line MinGW-only (MinGW untested).
All test targets build; PerfIntelligenceTests 100/0. Server contract and privacy draft: `docs/telemetry-*.md`.

## 2026-12-04 occlusion run

Kit used: `C:\Qt\6.12.1\mingw_64` with `C:\Qt\Tools\mingw1510_64` (the 6.12.0 MinGW paths above no longer exist;
`out/build` still caches them). All 10 test exes passed, 236 total: new `OcclusionTests` 9 (briefly shows test
windows on the desktop), `VideoPlayerRainTests` 25. LIAS refused to run (`PROJECT_MISMATCH`, needs `--rebind`).

## 2026-12-05 occlusion run

Qt 6.12.1 / mingw1510 scratch build of app and tests passed; 10 test exes, 239 tests (Occlusion 11,
VideoPlayerRain 26, Shuffle 17, BackupHash 12; NativeBridge not built). Live test: `scripts/tests/live/
LiveOcclusionTest.ps1` (start hidden, see header); `Restore-Motiva.ps1` runs as a separate watchdog, restores
registry, libraries and recovery state from `out/livetest-runs/<run>/backup`, verifies them and relaunches Motiva.

## Python occlusion benchmark (added 2026-12-05)

`scripts/bench/` (see its README): `run_benchmarks.py` drives `host/` (`MotivaBenchHost`, real wallpaper classes,
app name `MotivaBench`, built to `out/bench-build` with Qt 6.12.1 / mingw1510). Baseline = same binary with
`MOTIVA_NO_OCCLUSION=1` + `MOTIVA_NO_REGION_CLIP=1`. Preflight and a 1-repetition smoke run passed.
Full run `out/bench-runs/full1` FAILED (exit 1): other windows appeared, 40 of 48 intervals contaminated; no valid
before/after comparison yet. A fail-fast contamination guard was added afterwards and has NOT been run live.
Unexplained: `full1` optimized muted rep 1 rapid cover/uncover recorded no occlusion change (smoke run recorded 24).
Validation suite (2026-12-06, `scripts/bench/validation/`, results `out/bench-runs/20261206-145145-validation/REPORT.md`): T1 pixel-capture restore (no black/stale frames in 40 trials; ETW/PresentMon blocked, not elevated), T2 H.264 hardware decode verified (D3D11VA, VideoDecode engine), T3 RAPL package power covered 3.1 W vs 11.8 W baseline, T4 blocked (one display). Open: occlusion never engaged in 4/4 optimized covered sessions of T3 run A (cause unknown; echoes the full1 rapid-cover anomaly above).
Final validation (2026-12-06, `scripts/bench/validation/final/`, `out/bench-runs/20261206-final-validation/FINAL_VALIDATION_REPORT.md`): verified-restore harness (`safe_session.py`/`run_safe.py`, self-tested), occlusion repro 15/15 engaged (Run A cause still unknown), counterbalanced RAPL package energy covered 2.86 W vs 11.09 W baseline (n=10/14 valid), ETW captured via user-approved UAC run (DXGI Present: 0 during covers, normal cadence on resume; scan-out not isolated). Overall verdict Partial.
Final readiness (2026-12-06, `scripts/bench/validation/readiness/`, `out/bench-runs/20261206-185034-final-readiness/FINAL_READINESS_REPORT.md`): read-only re-analysis; ETL clock alignment (QPC, header offsets) verified against host present counter 45/45; Run A still unresolved; multi-monitor still blocked. Verified by script run, not C++ changes.
All-feasible pass (2026-12-06, `scripts/bench/validation/complete/`, `out/bench-runs/20261206-all-feasible/FINAL_READINESS_REPORT.md`): 239/239 unit tests (fresh Qt 6.12.1 scratch build in `out/regression-20261206/`), burst cover/uncover 8/8, tkinter app-window covers 6/6, host hard-kill leaves desktop intact, no unresolved DLLs. Harness lesson: `Covers.open` HWND_TOPMOST intermittently fails, so enforce and record the topmost flag (a harness-side cause is consistent with Run A, unproven). Deferred hardware tests and resume steps: `INCOMPLETE-TESTS-BY-BUDGET.md` (repo root); `make_portable_bundle.py` builds a self-contained harness for a second PC.
