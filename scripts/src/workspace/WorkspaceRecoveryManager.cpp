#include "workspace/WorkspaceRecoveryManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

#include <algorithm>

namespace motiva::workspace {

namespace {

const QString kCurrentName = QStringLiteral("workspace-layout.json");
const QString kLastKnownGoodName = QStringLiteral("last-known-good.json");
const QString kBackupsDirName = QStringLiteral("backups");
const QString kQuarantineDirName = QStringLiteral("quarantine");

// Copies `from` to `to`, replacing `to` only after the copy is complete.
bool copyReplacing(const QString& from, const QString& to)
{
    const QString temp = to + QStringLiteral(".tmp");
    QFile::remove(temp);
    if (!QFile::copy(from, temp)) {
        return false;
    }
    QFile::remove(to);
    if (!QFile::rename(temp, to)) {
        QFile::remove(temp);
        return false;
    }
    return true;
}

} // namespace

const char* toString(LoadSource s)
{
    switch (s) {
    case LoadSource::Current: return "Current";
    case LoadSource::LastKnownGood: return "LastKnownGood";
    case LoadSource::Backup: return "Backup";
    case LoadSource::Empty: return "Empty";
    }
    return "Unknown";
}

WorkspaceRecoveryManager::WorkspaceRecoveryManager(QString root)
    : m_root(std::move(root))
{
}

QString WorkspaceRecoveryManager::currentPath() const
{
    return QDir(m_root).filePath(kCurrentName);
}

QString WorkspaceRecoveryManager::lastKnownGoodPath() const
{
    return QDir(m_root).filePath(kLastKnownGoodName);
}

QString WorkspaceRecoveryManager::backupDir() const
{
    return QDir(m_root).filePath(kBackupsDirName);
}

QString WorkspaceRecoveryManager::quarantineDir() const
{
    return QDir(m_root).filePath(kQuarantineDirName);
}

QString WorkspaceRecoveryManager::timestampForNow()
{
    return QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
}

void WorkspaceRecoveryManager::setMigration(int fromVersion, MigrationFn fn)
{
    m_migrations.emplace_back(fromVersion, std::move(fn));
}

SaveStatus WorkspaceRecoveryManager::save(const LayoutSnapshot& snapshot, SaveFault fault)
{
    if (!QDir().mkpath(m_root)) {
        return SaveStatus::CreateDirError;
    }
    const SaveStatus status = saveLayoutFile(currentPath(), snapshot, fault);
    if (status != SaveStatus::Ok) {
        // Current may be partially replaced only by the atomic swap, which keeps the old file;
        // last-known-good and backups are not touched on any failure.
        return status;
    }

    // Verify the file that was just written before it becomes a recovery point.
    LayoutSnapshot verify;
    if (loadLayoutFile(currentPath(), verify) != LoadStatus::Ok) {
        return SaveStatus::CommitError;
    }

    if (!QDir().mkpath(backupDir())) {
        return SaveStatus::Ok; // current is saved; backup rotation failed, nothing else changes
    }
    const QString backupPath = QDir(backupDir()).filePath(
        QStringLiteral("layout-%1.json").arg(timestampForNow()));
    QString uniquePath = backupPath;
    for (int n = 1; QFile::exists(uniquePath); ++n) {
        uniquePath = backupPath.left(backupPath.size() - 5) + QStringLiteral("-%1.json").arg(n);
    }
    if (QFile::copy(currentPath(), uniquePath)) {
        rotateBackups();
        promoteLastKnownGood(currentPath());
    }
    return SaveStatus::Ok;
}

bool WorkspaceRecoveryManager::quarantine(const QString& path, RecoveryLoadResult& result)
{
    if (!QDir().mkpath(quarantineDir())) {
        result.warnings.push_back(QStringLiteral("could not create quarantine folder for %1").arg(path));
        return false;
    }
    const QString dest = QDir(quarantineDir()).filePath(
        QStringLiteral("layout-%1.corrupt").arg(timestampForNow()));
    QString uniqueDest = dest;
    for (int n = 1; QFile::exists(uniqueDest); ++n) {
        uniqueDest = dest.left(dest.size() - 8) + QStringLiteral("-%1.corrupt").arg(n);
    }
    // Copy, never move or delete: the bad file stays where it is until something replaces it.
    if (!QFile::copy(path, uniqueDest)) {
        result.warnings.push_back(QStringLiteral("could not quarantine %1").arg(path));
        return false;
    }
    result.quarantined.push_back(uniqueDest);
    result.warnings.push_back(QStringLiteral("quarantined %1 -> %2").arg(path, uniqueDest));
    return true;
}

bool WorkspaceRecoveryManager::tryLoad(const QString& path, LayoutSnapshot& out, RecoveryLoadResult& result)
{
    if (!QFileInfo::exists(path)) {
        return false; // absent is not corrupt: nothing to quarantine
    }
    LayoutSnapshot snap;
    const LoadStatus status = loadLayoutFile(path, snap);
    if (status == LoadStatus::ReadError) {
        result.warnings.push_back(QStringLiteral("could not read %1").arg(path));
        return false; // unreadable: do not copy it, we could not read it either
    }
    if (status == LoadStatus::SchemaTooOld) {
        // parseLayout does not expose old-schema bodies, so read the raw bytes for the hook.
        // The hook's registry key is the file's schema version, read from the raw JSON.
        QFile f(path);
        const QByteArray raw = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        const QJsonObject body = QJsonDocument::fromJson(raw).object().value(QStringLiteral("body")).toObject();
        const int fileSchema = body.value(QStringLiteral("schemaVersion")).toInt(-1);
        for (const auto& [from, fn] : m_migrations) {
            if (from == fileSchema && fn && fn(raw, snap)) {
                out = std::move(snap);
                result.warnings.push_back(QStringLiteral("migrated %1 from schema %2").arg(path).arg(fileSchema));
                return true;
            }
        }
    }
    if (status != LoadStatus::Ok) {
        result.warnings.push_back(QStringLiteral("%1 failed validation: %2")
                                      .arg(path, QString::fromLatin1(toString(status))));
        quarantine(path, result);
        return false;
    }
    out = std::move(snap);
    return true;
}

std::vector<QString> WorkspaceRecoveryManager::listBackupsNewestFirst() const
{
    const QStringList names = QDir(backupDir()).entryList(
        QStringList{QStringLiteral("layout-*.json")}, QDir::Files, QDir::Name);
    std::vector<QString> paths;
    paths.reserve(static_cast<std::size_t>(names.size()));
    for (const QString& n : names) {
        paths.push_back(QDir(backupDir()).filePath(n));
    }
    // Names embed a UTC timestamp, so lexicographic order is chronological.
    std::sort(paths.begin(), paths.end(), [](const QString& a, const QString& b) { return a > b; });
    return paths;
}

void WorkspaceRecoveryManager::rotateBackups()
{
    const std::vector<QString> newest = listBackupsNewestFirst();
    for (std::size_t i = static_cast<std::size_t>(kKeepBackups); i < newest.size(); ++i) {
        QFile::remove(newest[i]); // only backup copies are pruned; quarantine is never touched
    }
}

bool WorkspaceRecoveryManager::promoteLastKnownGood(const QString& fromPath)
{
    return copyReplacing(fromPath, lastKnownGoodPath());
}

RecoveryLoadResult WorkspaceRecoveryManager::load()
{
    RecoveryLoadResult result;

    if (tryLoad(currentPath(), result.snapshot, result)) {
        result.source = LoadSource::Current;
        return result;
    }
    if (tryLoad(lastKnownGoodPath(), result.snapshot, result)) {
        result.source = LoadSource::LastKnownGood;
        result.warnings.push_back(QStringLiteral("loaded last-known-good layout"));
        return result;
    }
    for (const QString& backup : listBackupsNewestFirst()) {
        if (tryLoad(backup, result.snapshot, result)) {
            result.source = LoadSource::Backup;
            result.warnings.push_back(QStringLiteral("loaded backup %1").arg(backup));
            return result;
        }
    }

    result.snapshot = LayoutSnapshot{};
    result.source = LoadSource::Empty;
    result.warnings.push_back(QStringLiteral("no valid layout found; starting empty"));
    return result;
}

} // namespace motiva::workspace
