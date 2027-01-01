#pragma once

#include "workspace/LayoutPersistence.h"

#include <QString>

#include <functional>
#include <string>
#include <vector>

namespace motiva::workspace {

// Recovery for the layout database (M02-T04, PERSISTENCE_AND_RECOVERY.md section 2).
//
// Each of these is a separate SQLite database (D-010). Folder layout under `root`:
//   workspace-layout.db          current
//   last-known-good.db           copy taken only after a verified save
//   backups/layout-<UTC>.db      rotated, newest kKeepBackups kept
//   quarantine/layout-<UTC>.corrupt  files that failed validation; never deleted automatically
//
// Load order: current -> the newer of last-known-good and the newest valid backup -> empty (with warning).
// last-known-good wins unless a valid backup with different bytes has a later modification time
// (that is what a failed promotion leaves behind).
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

// Migration hook for databases with schema below kLayoutSchemaVersion. loadLayoutFile refuses to
// expose old-schema rows, so the hook receives the path of the verified pre-migration copy
// (backups/pre-migrate-vN.db) and must produce the snapshot itself. Returns true when `out` is
// filled. No real migrations exist yet; with no hook registered, a SchemaTooOld file is
// quarantined like any other invalid file.
using MigrationFn = std::function<bool(const QString& copyPath, LayoutSnapshot& out)>;

class WorkspaceRecoveryManager {
public:
    explicit WorkspaceRecoveryManager(QString root);

    QString currentPath() const;
    QString lastKnownGoodPath() const;
    QString backupDir() const;
    QString quarantineDir() const;

    // Saves `snapshot` as current, then writes a backup and refreshes last-known-good from the file
    // just written (verified by re-reading it). The two recovery points are independent; if neither
    // can be written the result is RecoveryPointError.
    // Before anything is replaced: refuses if current or last-known-good is SchemaTooNew, and copies
    // an invalid current to quarantine (refusing with QuarantineError if that copy fails).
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
    // Writes and reads back backups/pre-migrate-v<fileSchema>.db (section 7) before a migration hook runs.
    bool writePreMigrationBackup(int fileSchema, const QByteArray& raw, QString& copyPath,
                                 RecoveryLoadResult& result);
    void rotateBackups();
    std::vector<QString> listBackupsNewestFirst() const;
    bool promoteLastKnownGood(const QString& fromPath);
    bool preserveBeforeOverwrite(const QString& path, const QByteArray& bytes);
    QString nextBackupPath() const;

    QString m_root;
    std::vector<std::pair<int, MigrationFn>> m_migrations;
};

} // namespace motiva::workspace
