# Data model

> **Implementation note (2027-01-01):** the code (`LayoutPersistence`, `WorkspaceRecoveryManager`) uses the JSON
> design. D-010 (SQLite) is not implemented; D-010 stands and the code is to move to SQLite (D-022).

**Decision D-010 (accepted 2026-12-23): layout is stored in SQLite.** The earlier JSON-file design below is
superseded. Not decided: the database file (the existing `.mtv` library or a separate SQLite file) and the
table schema. Design them from the existing database code (`scripts/src/LibraryDatabase.cpp`, `.mtv` migrations
up to v9) before M02-T05. The JSON document, file location and migration text below are historical and must
be rewritten.

## File location (SUPERSEDED, historical)

Former design: `%APPDATA%\Motiva\workspace\workspace-layout.json`. Replaced by D-010. Backups location to be redesigned.

## Top-level document (schema v1 — proposed)

```json
{
  "schemaVersion": 1,
  "writtenBy": "Motiva <version>",
  "writtenAtUtc": "2026-12-12T00:00:00Z",
  "checksum": "sha256:<hex of canonical body>",
  "mode": "independent | connected | hybrid",
  "shell": {
    "autoArrangeAtSave": false,
    "alignToGridAtSave": false,
    "desktopMetricsAtSave": { "origin": [0,0], "size": [3840,1080] },
    "dpiScaleAtSave": 1.5
  },
  "monitors": [
    { "monitorId": "DISPLAY1|<edid-or-index>", "geometry": [0,0,1920,1080], "dpi": 144,
      "viewport": { "x": 0, "y": 0, "w": 1920, "h": 1080 } }
  ],
  "regions": [
    { "regionId": "r-<uuid>", "label": "Work", "rect": [0,0,800,600], "style": "subtle" }
  ],
  "groups": [
    { "groupId": "g-<uuid>", "label": "Projects", "anchor": [100,100], "members": ["k-<hash>"] }
  ],
  "items": [
    { "key": "k-<hash>", "lastKnownParsingName": "C:\\Users\\...\\Desktop\\Tool.lnk",
      "workspacePos": [120, 140], "status": "placed | pending | missing | unknown",
      "lastVerifiedShellPos": [120, 140], "lastVerifiedAtUtc": "..." }
  ],
  "snapping": { "enabled": true, "gridPx": 96, "tolerancePx": 8 }
}
```

Notes:
- `items[].key` is a hash of the normalized parsing name (DATA_MODEL §Identity), so the file has no
  raw user paths beyond what is needed. `lastKnownParsingName` is kept only for matching and is
  user-private.
- Coordinates are workspace logical px. Conversion to shell px is in the coordinate engine.
- Unknown fields are preserved on save (forward compatibility).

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

- `schemaVersion` integer. Load of a higher version → `SchemaTooNew` (read-only mode, no overwrite).
- Migration n→n+1 is a pure function on the JSON object, run only after `snapshotBeforeMigration()`.
- Migration failure keeps the original file untouched and reports `CorruptLayout`.

## Limits

- Max items 5 000; max regions 200; max groups 500 (warn above). Beyond that, the file is still written
  but the UI refuses new entries.

## What is NOT stored

- Icon bitmaps, labels, file contents, thumbnails.
- Anything from Explorer's private `Bags` registry values beyond diagnostics.
