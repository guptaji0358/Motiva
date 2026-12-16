#pragma once

#include "workspace/WorkspaceModel.h"

#include <QByteArray>
#include <QString>

#include <cstddef>
#include <string>
#include <vector>

namespace motiva::workspace {

// Layout persistence (M02-T03, D-010: layout is a JSON file, separate from .mtv).
//
// File format (canonical, UTF-8, compact):
//   {"body":{"items":[{"key":"...","x":0,"y":0}, ...],"schemaVersion":1},"checksum":"<sha256 hex>"}
//  - checksum = SHA-256 of the canonical serialisation of "body" (QJsonDocument::Compact, keys sorted).
//  - Positions are stored as workspace units. On apply they are clamped to the model's bounds (D-011).
//
// Load order: parse -> checksum -> schema version -> items. The first failure wins.
// Save is atomic with respect to the target file: at every point either the old or the new
// complete file is at `path`, never a partial one (see saveLayoutFile).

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
    Malformed,         // not valid JSON, or fields have the wrong type / range
    ChecksumMismatch,  // structure parsed but the checksum does not match the body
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

// Canonical serialisation of a snapshot (the exact bytes saveLayoutFile writes).
QByteArray serializeLayout(const LayoutSnapshot& snapshot);

// Pure parse of bytes (no file I/O). Fills `out` only when the result is Ok.
LoadStatus parseLayout(const QByteArray& bytes, LayoutSnapshot& out);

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
