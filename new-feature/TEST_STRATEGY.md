# Test strategy

## 1. Levels

| Level | What | Where | Runs in CI/agent? |
|---|---|---|---|
| U1 Pure logic | Coordinate engine, snap, layout engine, camera, reconcile plan, identity normalization, region/group ops | `scripts/tests/Workspace*Tests.cpp` (new), Qt Test | Yes, anywhere |
| U2 Persistence | Atomic write, checksum, quarantine, migration, backup rotation with fault injection | Temp dir under `%TEMP%` | Yes |
| U3 Shell adapter (fake) | Controller logic against a fake `IFolderView` interface | Unit | Yes |
| I1 Shell read-only | Enumerate real desktop, read positions, no writes | Developer machine | With user present |
| I2 Shell write, isolated | Create test `.lnk` in a test folder; move only that item; restore | Dev machine, user approved | No, manual |
| I3 Explorer restart | `explorer.exe` restart with the test item | Dev machine, user approved | No, manual |
| I4 Topology | Monitor unplug/replug, resolution, DPI (requires hardware) | Dev machine | No, manual |
| S1 Soak | 100 forced Explorer restarts with a 50-item test layout (redefined by D-022, 2027-01-01) | Dev machine, user approved | No |
| R1 Regression | Existing six/seven suites: must still pass | `scripts/tests`, release build | Yes |

## 2. Rules for evidence

- A test result is recorded only with: date, command, build hash (`git rev-parse --short HEAD` and
  whether the tree was dirty), machine (CPU, Windows build), and the raw pass/fail counts.
- `NOT RUN` is a valid result. It must state the reason.
- No test may move items on the user's real desktop without a recorded user approval for that run.
- Experiments that create shortcuts must create them only in `%TEMP%\MotivaWorkspaceExp\` or a folder
  the user names, and they must delete only what they created.

## 3. Grep gates (run before every merge)

- No `LVM_` or `SysListView32` writes in `scripts/src/Workspace*` (reads allowed only in diagnostics).
- No `#include` of Binary Rain files from `scripts/src/Workspace*` or `Ambient*`.
- No `VdDesktopChrome` symbols referenced from workspace code.
- Pure-engine files do not include `shobjidl.h`, `objbase.h`, or `windows.h`.

## 4. Fault injection list (U2/U3)

Torn write (kill between temp write and replace), disk full (simulated write error), read-only file,
checksum mismatch, schema too new, schema too old, truncated JSON, duplicate key, empty file, 10 000
items, unicode names, names with commas and quotes, shell not ready, shell returns `E_ACCESSDENIED`,
verify mismatch, batch abort threshold.

## 5. Existing tests to keep green

`scripts/tests/` contains `BackupHashTests`, `BinaryRainTests` (must not be affected but must still
pass), `DesktopScalingTests`, `NativeBridgeTests`, `OcclusionTests`, `PerfIntelligenceTests`,
`PlaylistShuffleTests`, `VdDesktopTests`, `VdWindowTests` (opt-in), `VideoPlayerRainTests`,
`WebMediaNameTests`. Exact counts are recorded in `.claude/memory/development-workflow.md`, not here;
run them and record the actual counts.

## 6. Environment

- Build toolchain: Qt 6.12.0 with MinGW 13.1 (repo memory). Build with `build-and-deploy.bat` or
  CMake per `.claude/memory/development-workflow.md`.
- Desktop tests need an interactive session. Agents without a desktop must mark I-level tests `NOT RUN`.

## 7. Exit criteria per milestone

Listed in each milestone file under "Definition of done". No milestone is done with U-level tests
failing or with an unrun I-level test that its acceptance criteria require.
