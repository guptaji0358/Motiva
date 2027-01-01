# Data model

**Decision D-010 (accepted 2026-12-23): layout is stored in SQLite.** Implemented 2027-01-01
(TASK-033) in `LayoutPersistence` and `WorkspaceRecoveryManager`, with temp-folder tests. Nothing in
the application calls `save()` yet.

## Database file

A separate SQLite file, not the `.mtv` library: the library is a portable, exportable user document with
its own recovery, while icon positions belong to one machine's desktop, and damage to one store must
not affect the other. The folder is whatever root `WorkspaceRecoveryManager` is given (intended:
`%APPDATA%\Motiva\workspace\`). File name: `workspace-layout.db`.

## Schema v1

`PRAGMA application_id = 0x4D54574C` ("MTWL"), `PRAGMA user_version = 1`, `journal_mode = DELETE`,
`synchronous = FULL`.

```sql
CREATE TABLE layout_items(seq INTEGER PRIMARY KEY, item_key TEXT NOT NULL, x INTEGER NOT NULL, y INTEGER NOT NULL);
CREATE TABLE layout_meta(name TEXT PRIMARY KEY, value TEXT NOT NULL);  -- 'checksum'
```

- `checksum` is SHA-256 of the canonical compact JSON of `{items, schemaVersion}`. SQLite does not
  detect a changed value by itself; the checksum does.
- Positions are workspace logical px; conversion to shell px is in the coordinate engine.
- Items with an empty key are allowed; a repeated non-empty key is rejected on load and on save.
- Not stored yet (were proposed for the earlier JSON design): mode, shell metrics, monitors, regions,
  groups, per-item status, snapping. Adding them needs a new `user_version` and a migration.
- No unknown-field preservation: a higher `user_version` is refused, never rewritten.
- The earlier JSON file (`workspace-layout.json`) was never written by the application, so there is no
  JSON import.

## Identity

- Key = `k-` + hex(SHA-256(normalize(parsingName) + "|" + itemType)).
- Normalization: resolve `.lnk` target only for matching (not for the key), lower-case, collapse
  separators, strip trailing separator.
- Rename candidate (user decision 2026-12-31): equal non-empty NTFS file ID (including the volume
  serial) + same type, with the old key missing and exactly one new candidate. Path, folder and
  target never match. Otherwise the old item stays `missing` and is reported.
- Not wired (2026-12-31): nothing reads the file ID from the shell or stores it in the layout file,
  so no rename is auto-matched in the running code. This settles O-ID-2 as the match signal.

## Versioning and migration

- `PRAGMA user_version` is the schema version. A higher one loads as `SchemaTooNew` and is never
  overwritten. A version that differs while the rows still verify as the current schema is a damaged
  header (`ChecksumMismatch`), not a newer file.
- A lower one goes to the registered migration hook, which reads a verified copy
  `backups/pre-migrate-vN.db`. No migration exists (v1 is the first schema).
- Migration failure leaves the original untouched; the file is quarantined.

## Limits

- Max items 5 000; max regions 200; max groups 500 (warn above). Beyond that, the file is still written
  but the UI refuses new entries.

## What is NOT stored

- Icon bitmaps, labels, file contents, thumbnails.
- Anything from Explorer's private `Bags` registry values beyond diagnostics.
