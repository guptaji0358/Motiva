# M06-T05 upgrade drill

Run: 2026-12-16, on `8ee0a2b` (`feat/occlusion-shuffle-native`). Qt 6.12.1, MinGW GCC 15.1.0, Debug,
fresh scratch build of `scripts/tests`. Temp folders only (`QTemporaryDir`); no real profile, desktop or
Explorer involved.

## Verdict

**T05 is not passed as written ("install older schema file → migrate → verify backup present").**

1. **No real older schema exists.** `kLayoutSchemaVersion` is 1 and was 1 in the first persistence commit
   (`d76721a`). No migration is registered anywhere, and nothing outside the tests constructs
   `WorkspaceRecoveryManager`. Only the hook (`setMigration`) exists. The drill therefore uses a
   synthetic, test-only schema 0 and a test-only migration function. A real v0 → v1 upgrade is
   **NOT RUN**, because there is nothing to run.
2. **No pre-migration backup is made.** `PERSISTENCE_AND_RECOVERY.md` §7 requires
   `backups\pre-migrate-vN.json` before a migration runs. It is not implemented, so the "verify backup
   present" step **fails**.

## Results

`scripts/tests/WorkspaceUpgradeDrillTests.cpp`: exit 0, QtTest totals 18 passed, 0 failed, 0 skipped
(totals include init/cleanup and the 4 tests that hit an expected failure).

| Check | Result |
|---|---|
| Hand-built schema 0 file (valid checksum) is detected as `SchemaTooOld` | PASS |
| Migration through the hook: 50/50 items, keys and positions exact (incl. non-ASCII key, negative coords) | PASS |
| `load()` alone, run twice, leaves the old file byte-identical | PASS |
| Saving the migrated layout reloads as schema 1 with no hook registered | PASS |
| Save interrupted by torn temp write: old file intact, next start migrates again | PASS |
| Save interrupted after temp write: same | PASS |
| Save interrupted during swap (injected before the first rename): same | PASS |
| Old-schema `last-known-good.json` is migrated | PASS |
| Old-schema file in `backups\` is migrated | PASS |
| No hook: file quarantined byte-exact, load returns `Empty` | PASS |
| Hook registered for another version is not called | PASS |
| Hook returns false: file quarantined byte-exact | PASS |
| `backups\pre-migrate-v0.json` exists after migration | **XFAIL** (gap A) |
| Original bytes still exist somewhere after migrate + first save | **XFAIL** (gap B) |
| Invalid hook output (duplicate keys) is rejected | **XFAIL** (gap C) |
| Failed `save()` of that invalid output leaves current unchanged | **XFAIL** (gap D) |

Regression on the same build: `WorkspaceRecoveryTests` 12/12, `WorkspacePersistenceTests` 24/24.
Other suites were not run.

## Gaps found

Not fixed here: this task is the drill, and T02 is running against the same code in parallel. Each gap
is a `QEXPECT_FAIL` and will show as XPASS once fixed.

- **A. No pre-migration backup.** `WorkspaceRecoveryManager::tryLoad`, the `SchemaTooOld` branch, calls
  the hook without copying the file first.
- **B. The old file is lost on the first save.** A successful migration does not quarantine or copy the
  original. `save()` replaces current, then copies the *new* file to `backups\` and last-known-good. In
  the drill, no file under the workspace root held the original bytes afterwards. A wrong-but-valid
  migration would be unrecoverable.
- **C. Hook output is not validated.** Whatever the hook returns with `true` is reported as
  `LoadSource::Current`. §7 says a migrated file that fails validation is quarantined and the
  pre-migration copy restored.
- **D. `save()` verifies after the swap.** A snapshot that serialises but does not parse back (duplicate
  keys, wrong `schemaVersion`) replaces a good current file, and only then does `save()` return
  `CommitError`. This is not migration-specific; it affects any caller. Validating the bytes or the temp
  file before `swapIntoPlace` would close it.

Suggested order before any schema 2 ships: D, then A (which also closes B), then C.

## Test-harness note

`motiva::workspace::toString(LoadSource | LoadStatus | SaveStatus)` returns a string literal. QTest
picks up `toString` by ADL and `free()`s the result, so a **failing** `QCOMPARE` on these enums crashes
with `0xC0000374` instead of printing the failure (seen under gdb during this drill). The new file
compares them as `int`. The existing workspace tests compare the enums directly and are exposed the
first time one of those comparisons fails.

## Reproduce

```powershell
$env:PATH = "C:\Qt\Tools\mingw1510_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.12.1\mingw_64\bin;$env:PATH"
```

```powershell
C:\Qt\Tools\CMake_64\bin\cmake.exe -S scripts/tests -B out/t05 -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64
```

```powershell
C:\Qt\Tools\CMake_64\bin\cmake.exe --build out/t05 --target WorkspaceUpgradeDrillTests
```

```powershell
Start-Process out/t05/WorkspaceUpgradeDrillTests.exe -ArgumentList '-o','out/t05/drill.txt,txt' -Wait -NoNewWindow; Get-Content out/t05/drill.txt
```
