#pragma once

#include "workspace/LayoutPersistence.h"

#include <QString>

#include <functional>
#include <string>
#include <vector>

namespace motiva::workspace {

// Recovery for the layout file (M02-T04, PERSISTENCE_AND_RECOVERY.md section 2).
//
// Folder layout under `root`:
//   workspace-layout.json        current
//   last-known-good.json         copy taken only after a verified save
//   backups/layout-<UTC>.json    rotated, newest kKeepBackups kept
//   quarantine/layout-<UTC>.corrupt  files that failed validation; never deleted automatically
//
// Load order: current -> last-known-good -> newest valid backup -> empty (with warning).
// A file that fails validation is copied into quarantine/ before anything else touches it.

inline constexpr int kKeepBackups = 10;

enum class LoadSource {
    Current,
    LastKnownGood,
    Backup,
    Empty              // nothing valid found; caller starts with an empty layout
};

const char* toString(LoadSource s);

struct RecoveryLoadResult {
    LoadSource source = LoadSource::Empty;
    LayoutSnapshot snapshot;              // empty when source == Empty
    std::vector<QString> quarantined;     // quarantine copies made during this load
    std::vector<QString> warnings;        // human-readable, for the log / UI
};

// Migration hook for files with schema below kLayoutSchemaVersion. parseLayout (T03) refuses to
// expose old-schema bodies, so the hook receives the raw bytes and must produce the snapshot itself.
// Returns true when `out` is filled. No real migrations exist yet (T04 scope); with no hook
// registered, a SchemaTooOld file is quarantined like any other invalid file.
using MigrationFn = std::function<bool(const QByteArray& raw, LayoutSnapshot& out)>;

class WorkspaceRecoveryManager {
public:
    explicit WorkspaceRecoveryManager(QString root);

    QString currentPath() const;
    QString lastKnownGoodPath() const;
    QString backupDir() const;
    QString quarantineDir() const;

    // Saves `snapshot` as current. On success, rotates backups and then refreshes last-known-good
    // from the file just written (verified by re-reading it). On failure nothing else changes:
    // last-known-good and backups are untouched.
    SaveStatus save(const LayoutSnapshot& snapshot, SaveFault fault = SaveFault::None);

    // Loads with the fallback order above. Never deletes files.
    RecoveryLoadResult load();

    // Registers a migration for snapshots at schema version `fromVersion`.
    void setMigration(int fromVersion, MigrationFn fn);

    // Test helpers (public so tests can simulate older/newer/corrupt files).
    static QString timestampForNow();

private:
    // Validates the file at `path`. On a validation failure, copies it to quarantine first.
    // Returns Ok and fills `out` when the file is usable (after migration if needed).
    bool tryLoad(const QString& path, LayoutSnapshot& out, RecoveryLoadResult& result);
    bool quarantine(const QString& path, RecoveryLoadResult& result);
    void rotateBackups();
    std::vector<QString> listBackupsNewestFirst() const;
    bool promoteLastKnownGood(const QString& fromPath);

    QString m_root;
    std::vector<std::pair<int, MigrationFn>> m_migrations;
};

} // namespace motiva::workspace
