# M06-T02 — corruption drill (run 2026-12-16)

Code under test: `LayoutPersistence` and `WorkspaceRecoveryManager`, starting from `8ee0a2b`.
Tests: `scripts/tests/WorkspaceCorruptionTests.cpp` (new) and one new target at the end of `scripts/tests/CMakeLists.txt`.
All files were created in `QTemporaryDir` under `%TEMP%`. No app data, desktop, Explorer or running Motiva was touched.

## Verdict

- The first run of the drill (unmodified code) recovered from the four named corruptions but reproduced 5 defects,
  F1-F5, in edge paths.
- **All 5 are fixed** in those two classes, plus F6 (found by the parallel T05 drill). The drill now passes with no
  expected failures.

## How it was run

Qt 6.12.1, GCC 15.1.0 (`mingw1510_64`), Ninja, Release, Windows 11, scratch build of `scripts/tests`.

| Suite | Before the fixes | After the fixes |
|---|---|---|
| `WorkspaceCorruptionTests` | 48 passed, 5 of them containing an XFAIL (F1-F5), same on 3 runs | 59 passed, 0 failed, 0 skipped, 0 XFAIL |
| `WorkspacePersistenceTests` (existing, unmodified) | 24 passed | 24 passed |
| `WorkspaceRecoveryTests` (existing, unmodified) | 12 passed | 12 passed |
| All 25 `Workspace*Tests` executables in this branch, including the three above | not run | 461 passed, 0 failed suites |

Sibling `WorkspaceUpgradeDrillTests` (T05, uncommitted in its own worktree) was compiled against the fixed code in a
scratch folder: its XFAILs `originalBytesSurviveMigrateThenSave` (closed by F3) and
`saveOfInvalidMigrationResultKeepsCurrentFile` (closed by F6) turn into XPASS. With those two `QEXPECT_FAIL` lines
removed it is 18 passed, 0 failed. **Delete both lines when the two branches are merged.**

## Cases that hold

Fixture: 50 items. "Exact" means every key and both coordinates equal the last saved layout.

| Fault | Injected | Observed |
|---|---|---|
| Truncated | every prefix length, 0 to 1905 bytes (1906 points, parser) | all rejected |
| Truncated | current cut to 0, 1, 1/4, 1/2, n-1 bytes | exact layout from last-known-good; 1 byte-exact quarantine copy; load leaves the bad file in place; next save heals |
| Truncated | current + last-known-good | exact layout from backup; 2 quarantine copies |
| Truncated | current + LKG + both backups | empty with 4 quarantine copies; every pre-existing file byte-identical after load |
| Flipped | every single-bit flip of the file (15 248, parser) | 15 217 rejected; 31 loaded with identical items; **0 loaded as a different layout** |
| Flipped | XOR 0xFF at first byte, key, coordinate, checksum, last byte; valid-JSON digit change; all NUL | exact layout from last-known-good + quarantine |
| Flipped | same digit change in current + LKG | exact layout from backup |
| Wrong schema | version 2, 999, 0, -1, 1.5, `"1"`, null, missing (all correctly checksummed) | exact layout from last-known-good + quarantine |
| Wrong schema | items missing / object / number element / duplicate key / string x / out-of-range y; top-level array; no checksum | same |
| Locked | current held with share mode 0 | `ReadError`, exact layout from last-known-good, **not** quarantined, no file changed; loads as current after unlock |
| Locked | save while current held with share mode 0 | `CommitError`; whole folder byte-identical, no `.tmp`/`.bak` left |
| Locked | save while current held without `FILE_SHARE_DELETE` | `CommitError`, folder unchanged; same save succeeds after release |
| Locked | current + last-known-good held | exact layout from backup, no quarantine |
| Locked | every file held | `Empty`, no quarantine; saving that empty result fails; full layout back after unlock |
| Read-only folder | ACL deny create-file/create-folder, valid layout | loads as current; `TempWriteError`; folder unchanged; save works after ACL removed |
| Read-only folder | same, with truncated current | exact layout from last-known-good; no quarantine possible; save fails so the bad bytes stay; quarantined on the first load after ACL removed |
| Quarantine unusable | a file occupies the name `quarantine` | exact layout from last-known-good, warning, bad file untouched by load (but see F3) |

## Defects found and fixed

| ID | What happened on `8ee0a2b` | Fix | Regression tests |
|---|---|---|---|
| **F1** | After a downgrade, `save()` replaced the newer build's layout file. | `save()` returns `TargetSchemaTooNew` and changes nothing if current or last-known-good has a newer schema. | `newerSchemaFileIsNotOverwrittenBySave`, `newerSchemaLastKnownGoodIsNotOverwrittenBySave` |
| **F2** | Last-known-good was locked during a save, so it stayed stale; a later recovery returned the older layout although a newer valid backup existed. | `load()` prefers a valid backup that differs from last-known-good and has a later modification time. | `lockedLastKnownGoodDuringSaveThenCorruptCurrent`, `lastKnownGoodBeatsAnOlderBackup` |
| **F3** | If the quarantine copy failed, the next `save()` replaced the corrupt file and its bytes existed nowhere. | `save()` makes sure a byte-identical quarantine copy exists first, else returns `QuarantineError`. An invalid last-known-good is preserved the same way before promotion. | `corruptCurrentNotOverwrittenWhenQuarantineFailed`, `saveWithoutLoadQuarantinesCorruptFilesFirst` |
| **F4** | If `backups/` could not be created, `save()` returned `Ok` and wrote no last-known-good either. | Backup and last-known-good are written independently. If neither succeeds: `RecoveryPointError` (current is saved). | `unavailableBackupFolderStillLeavesARecoveryPoint`, `noRecoveryPointAtAllIsReported` |
| **F5** | Two backups in one millisecond (`layout-T.json`, `layout-T-1.json`) sorted with the older one first. | Sort by timestamp, then numeric suffix; a new suffix is one past the highest in use. | `sameMillisecondBackupsPreferTheLaterSave`, `backupSuffixesSortNumerically`, `rotationPrunesTheOldestSuffixes` |
| **F6** | `save()` validated only after the swap: a snapshot with duplicate keys (or the wrong schema version) replaced a good current file, then returned `CommitError`. | `saveLayoutFile` and `save()` parse the serialized snapshot first and return `InvalidSnapshot` with nothing written, not even a quarantine copy. | `invalidSnapshotIsRejectedBeforeAnythingChanges` (4 rows), `invalidSnapshotIsRejectedBySaveLayoutFile` |

Behaviour changes for whoever wires `save()` into the app (nothing calls it in production yet):

- Four new `SaveStatus` values, listed above. `RecoveryPointError` is the only one where current *was* replaced.
- A save over a `SchemaTooOld` file now leaves the old bytes in `quarantine/`. This is not the
  `backups/pre-migrate-vN.json` file that PERSISTENCE section 7 asks for.
- F2's comparison uses file modification times. A tool that rewrites mtimes on the workspace folder could change
  which of two valid recovery points is chosen.

## Also noticed, not fixed (outside F1-F5)

- Found by T05: migration hook output is not validated on load (duplicate keys come back as `Current`).
- PERSISTENCE §2 specifies `FlushFileBuffers` and `MoveFileExW(..., REPLACE_EXISTING | WRITE_THROUGH)`. The code uses
  `QFile::flush` and a two-step rename through `.bak`, so there is a moment with no file at the current path and no
  durability guarantee on power loss. A kill there should fall back to LKG, but it is weaker than the spec.
- `copyReplacing` removes last-known-good before renaming the new copy in: same kind of window.
- PERSISTENCE §5 (named mutex, refuse to overwrite externally edited file) is not implemented in these two classes.

## Not covered

- Real `%APPDATA%\Motiva\workspace`, a running Motiva with the feature on, real antivirus or OneDrive locks.
- Power loss or process kill during a real write (only the existing `SaveFault` injection points cover this).
- Disk full, network drives, non-NTFS volumes. Multi-bit corruption beyond the listed rows.
- Migration with a real migration function (that is T05).

## Reproduce

Git Bash, from the repo root:

```bash
export PATH="/c/Qt/Tools/mingw1510_64/bin:/c/Qt/6.12.1/mingw_64/bin:/c/Qt/Tools/CMake_64/bin:$PATH"
cmake -S scripts/tests -B out/m06-t02 -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64 -DCMAKE_BUILD_TYPE=Release
cmake --build out/m06-t02 --target WorkspaceCorruptionTests
out/m06-t02/WorkspaceCorruptionTests.exe -o result.txt,txt
```

The two read-only-folder tests add a deny ACE to their own temp folder with `icacls` and remove it again; they skip if
`icacls` fails.
