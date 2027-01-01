#pragma once

#include "workspace/WorkspaceModel.h"

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <string>
#include <vector>

namespace motiva::workspace {

// Layout persistence (M02-T03, D-010: layout is stored in SQLite, in its own file, not in .mtv).
//
// Database (PRAGMA application_id = kLayoutApplicationId, user_version = schema version):
//   layout_items(seq INTEGER PRIMARY KEY, item_key TEXT, x INTEGER, y INTEGER)
//   layout_meta(name TEXT PRIMARY KEY, value TEXT)    -- 'checksum' = layoutChecksum()
// Positions are workspace units. On apply they are clamped to the model's bounds (D-011).
//
// Load order: readable -> application id -> quick_check -> schema version -> items -> checksum.
// The first failure wins. Loading opens the database read-only.
// Save builds a complete new database beside the target, reads it back, then swaps it in, so the
// target is never partially written (see saveLayoutFile).

inline constexpr int kLayoutApplicationId = 0x4D54574C; // "MTWL"
inline constexpr int kLayoutSchemaVersion = 1;

struct LayoutItem {
    std::string key;
    WorkspacePoint position{};
};

struct LayoutSnapshot {
    int schemaVersion = kLayoutSchemaVersion;
    std::vector<LayoutItem> items;
};

enum class LoadStatus {
    Ok,
    NotFound,          // file does not exist
    ReadError,         // file exists but cannot be read
    Empty,             // zero bytes
    Malformed,         // not a layout database, damaged, or a field has the wrong type / range
    ChecksumMismatch,  // rows read but the checksum does not match them
    SchemaTooNew,      // written by a newer Motiva; not loaded, never overwritten
    SchemaTooOld,      // schema below the minimum this build can read (no migration yet)
    DuplicateKey       // two items share a non-empty key
};

const char* toString(LoadStatus s);

enum class SaveStatus {
    Ok,
    CreateDirError,    // parent folder missing and cannot be created
    TargetReadOnly,    // existing target is read-only; nothing was changed
    TempWriteError,    // temp file could not be written; target unchanged
    CommitError,       // temp written but swap into place failed; target unchanged
    InjectedFault,     // SaveFault used in a test; target unchanged
    InvalidSnapshot,   // the snapshot would not load back (duplicate keys, wrong schema); nothing was changed
    // Returned only by WorkspaceRecoveryManager::save():
    TargetSchemaTooNew, // current or last-known-good was written by a newer Motiva; nothing was changed
    QuarantineError,   // current is invalid and could not be copied to quarantine; current unchanged
    RecoveryPointError // current WAS saved, but neither a backup nor last-known-good could be written
};

const char* toString(SaveStatus s);

// Test-only fault points. Each one leaves the target file as it was before the call.
enum class SaveFault {
    None,
    TornTempWrite,     // write half of the temp file, then fail (simulates a kill mid-write)
    AfterTempWrite,    // temp complete, then fail before the swap (simulates a kill before commit)
    DuringSwap         // fail inside the swap (simulates a rename error)
};

// SHA-256 (hex) over the schema version and the items in order. Stored with the rows.
QByteArray layoutChecksum(const LayoutSnapshot& snapshot);

// Ok when the snapshot would load back: current schema, no repeated non-empty key.
LoadStatus validateSnapshot(const LayoutSnapshot& snapshot);

// The schema version recorded in a layout database, or -1 if it cannot be read.
int layoutFileSchema(const QString& path);

// Atomic write: temp file in the same folder, then swap. Creates the parent folder if missing.
SaveStatus saveLayoutFile(const QString& path, const LayoutSnapshot& snapshot,
                          SaveFault fault = SaveFault::None);

LoadStatus loadLayoutFile(const QString& path, LayoutSnapshot& out);

// Snapshot of the model's items, ordered by key, then by position, then by id.
LayoutSnapshot snapshotOf(const WorkspaceModel& model);

struct ApplyResult {
    std::size_t applied = 0;
    std::size_t clamped = 0;   // items whose saved position was outside the current bounds
};

// Adds every snapshot item to an empty model. Returns DuplicateItemKey (and adds nothing) if the
// snapshot repeats a non-empty key. Positions are clamped by the model (D-011).
ModelError applySnapshot(const LayoutSnapshot& snapshot, WorkspaceModel& model, ApplyResult* result = nullptr);

} // namespace motiva::workspace
