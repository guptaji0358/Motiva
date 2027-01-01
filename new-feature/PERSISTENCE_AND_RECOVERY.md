# Persistence and recovery

## 1. Principles

- The last valid layout is never discarded silently.
> D-010: the layout is stored in SQLite (schema in DATA_MODEL). Implemented 2027-01-01; no application
> code saves a layout yet.

- Shell state is authoritative for "where things are right now"; the layout file is authoritative for
  "where the user wants them".
- Every write is atomic. Every failure is detectable and reported.
- Recovery is always possible from a file the user can see (the backup folder).

## 2. Files and backups

```
<root>\                           intended: %APPDATA%\Motiva\workspace\
  workspace-layout.db              current
  workspace-layout.db.tmp          transient (only during write)
  last-known-good.db               copy of a saved file that passed read-back
  backups\
    layout-<UTC timestamp>.db      newest 10 kept
    pre-migrate-vN.db              written before a migration runs
  quarantine\
    layout-<timestamp>.corrupt     byte copies of files that failed validation, never deleted
```

Write procedure (`saveLayoutFile`, `WorkspaceRecoveryManager::save`):
1. Reject a snapshot that would not load back; refuse if current or last-known-good is from a newer schema.
2. Copy an invalid current to `quarantine` first; if that fails, change nothing.
3. Build a complete new database in `*.tmp`, in one transaction (`synchronous = FULL`).
4. Read it back and compare; only then swap it in (old file moved aside, restored if the rename fails).
   The target is never edited in place, so it never has a journal of Motiva's.
5. Read the saved file back, then write a backup and last-known-good.

Load procedure (read-only; never changes a layout file):
1. Readable, application id, `quick_check`, schema version, rows, checksum.
2. On failure: copy the bad file to `quarantine`, then take the newer of last-known-good and the newest
   valid backup, then start empty with a warning. An unreadable (locked) file is not quarantined.

A kill between the two renames in step 4 leaves no current file; load then uses the recovery points.

## 3. Reconciliation (saved layout vs. shell)

Runs on: startup, `TaskbarCreated`, topology change, user "Reconcile now", and after a failed batch.

| Situation | Action |
|---|---|
| Key in both, position matches | Mark `placed`, update `lastVerifiedShellPos`. |
| Key in both, position differs | Desired wins if user has "apply saved layout" on; otherwise adopt shell position and report the difference. Default: **report, do not write**. |
| Key in model, not in shell | Mark `missing`. Keep. |
| Key in shell, not in model | New item: default placement (non-overlapping free slot) only if "place new items" is on; default **off** (leave where Windows put it). |
| Rename candidate | Ask or auto-match per rule in DATA_MODEL. |
| Shell not ready | Do nothing; retry with backoff; status = waiting. |
| Preconditions fail (auto-arrange on) | Do not write; show warning with a one-click "turn off" that requires consent. |

Output: a `ReconcilePlan` (pure), then a dry-run report to the log. Writes happen only after the plan is
accepted by the coordinator.

## 4. Failed icon-position updates

- Each command yields a result; failed items keep their pending state and reason.
- Retry: up to 3 transient retries per item within one batch, then `pending` until next reconcile.
- If ≥ 25 % of a batch fails, stop writing and mark the batch `aborted` (protects against a broken
  shell state). Report.

## 5. Concurrency

- User action and Motiva's own writes both go through the coordinator. Last user command wins; pending
  Motiva writes for the same item are cancelled.
- Between batch start and end the coordinator rejects new batches (coalesced, see ARCHITECTURE §5).
- File writes are serialized on the single writer thread. A second Motiva instance is prevented by the
  existing single-instance mechanism; the workspace layer must also take a named mutex around
  `workspace-layout.db` for safety (not implemented).
- External edits to the layout file while Motiva runs: an edit that breaks the checksum is quarantined
  before the next save replaces it; detecting a valid external edit is not implemented.

## 6. Feature disable and rollback

- At enable, the feature records `original-positions.json`: a snapshot of every item's shell
  position at that time, with the shell metrics. This file is kept until the user confirms removal.
- "Disable and restore" applies the snapshot for items still present, reports items that no longer
  exist, and does not delete any item.
- "Disable and keep" leaves icons where they are.
- Rollback to a backup: load backup → reconcile → user confirms the plan → apply.

## 7. Interrupted migrations

- Migration runs only after a copy of the current file is written to `backups\pre-migrate-vN.db`.
- If the process dies mid-migration, the original file is still intact (migration never writes it). On next
  start the migration is re-run from the backup if `schemaVersion` is still old.
- A migrated file that fails validation is quarantined and the pre-migration copy is restored.

## 8. Explorer restart mid-write

- A batch in flight during Explorer crash: results are `ShellCallFailed`. Verification after
  readiness determines actual state; the model is updated from the observed state, not from the
  intended one.

## 9. What is NOT verified yet

- Whether Windows keeps positions set for items at offscreen coordinates across restart (E-04).
- Whether `GetItemPosition` after an Explorer restart returns the saved value (E-03).
- Whether Windows writes its own `Bags` values in a way that conflicts with a Motiva write in the same
  second (E-03 timing test).

## 10. Restoring written positions after an Explorer restart (TASK-032, 2027-01-01)

- `PositionRestorer` records only positions that Motiva wrote and verified, apart from the user's saved layout
  (`<AppData>/workspace/written-positions`, same persistence interface, positions in shell px).
- Restart signal: `TaskbarCreated` or a failed snapshot. It waits for the items (up to 10 s), settles 3 s,
  writes only drifted items, and stops after 3 passes or the 30 s budget.
- Never at startup (D-009). An item the user moved while Motiva watched is forgotten.
- Flags: `MOTIVA_ENABLE_WORKSPACE` and `workspace/enabled`, both off by default.
- Not verified on a live desktop (D-018). Nothing in the app writes positions yet.
