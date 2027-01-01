#include "workspace/WorkspaceRecoveryManager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

#include <algorithm>
#include <optional>

namespace motiva::workspace {

namespace {

const QString kCurrentName = QStringLiteral("workspace-layout.db");
const QString kLastKnownGoodName = QStringLiteral("last-known-good.db");
const QString kBackupsDirName = QStringLiteral("backups");
const QString kQuarantineDirName = QStringLiteral("quarantine");

struct BackupOrder {
    QString stamp;
    int sequence = 0; // 0 for "layout-<stamp>.json", n for "layout-<stamp>-<n>.json"
};

BackupOrder backupOrderOf(const QString& fileName)
{
    static const QRegularExpression re(
        QStringLiteral("^layout-(\\d{8}-\\d{6}-\\d{3})(?:-(\\d+))?\\.db$"));
    const QRegularExpressionMatch m = re.match(fileName);
    if (!m.hasMatch()) {
        return {}; // not a name we produce: sorts as oldest
    }
    return {m.captured(1), m.captured(2).toInt()};
}

// nullopt when the file is absent or cannot be read completely.
std::optional<QByteArray> readWhole(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    QByteArray bytes = f.readAll();
    if (f.error() != QFileDevice::NoError) {
        return std::nullopt;
    }
    return bytes;
}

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
    // Checked first: a snapshot that cannot be loaded back must not cause any write at all,
    // including the quarantine copies below.
    if (validateSnapshot(snapshot) != LoadStatus::Ok) {
        return SaveStatus::InvalidSnapshot;
    }
    if (!QDir().mkpath(m_root)) {
        return SaveStatus::CreateDirError;
    }

    LayoutSnapshot existing;
    bool mayPromote = true;
    if (QFileInfo::exists(currentPath())) {
        const std::optional<QByteArray> bytes = readWhole(currentPath());
        if (!bytes) {
            return SaveStatus::CommitError; // cannot tell what we would be replacing
        }
        const LoadStatus found = loadLayoutFile(currentPath(), existing);
        if (found == LoadStatus::SchemaTooNew) {
            return SaveStatus::TargetSchemaTooNew;
        }
        if (found != LoadStatus::Ok && !preserveBeforeOverwrite(currentPath(), *bytes)) {
            return SaveStatus::QuarantineError;
        }
    }
    if (const std::optional<QByteArray> bytes = readWhole(lastKnownGoodPath())) {
        const LoadStatus found = loadLayoutFile(lastKnownGoodPath(), existing);
        if (found == LoadStatus::SchemaTooNew) {
            return SaveStatus::TargetSchemaTooNew;
        }
        if (found != LoadStatus::Ok) {
            mayPromote = preserveBeforeOverwrite(lastKnownGoodPath(), *bytes);
        }
    }

    const SaveStatus status = saveLayoutFile(currentPath(), snapshot, fault);
    if (status != SaveStatus::Ok) {
        // Current may be partially replaced only by the atomic swap, which keeps the old file;
        // last-known-good and backups are not touched on any failure.
        return status;
    }

    // Verify the file that was just written before it becomes a recovery point.
    LayoutSnapshot verify;
    if (loadLayoutFile(currentPath(), verify) != LoadStatus::Ok ||
        layoutChecksum(verify) != layoutChecksum(snapshot)) {
        return SaveStatus::CommitError;
    }

    const bool backedUp = QDir().mkpath(backupDir()) && QFile::copy(currentPath(), nextBackupPath());
    if (backedUp) {
        rotateBackups();
    }
    const bool promoted = mayPromote && promoteLastKnownGood(currentPath());
    return backedUp || promoted ? SaveStatus::Ok : SaveStatus::RecoveryPointError;
}

QString WorkspaceRecoveryManager::nextBackupPath() const
{
    // One past the highest suffix in use, so a name freed by rotation is never reused.
    const QString stamp = timestampForNow();
    int sequence = 0;
    for (const QString& path : listBackupsNewestFirst()) {
        const BackupOrder order = backupOrderOf(QFileInfo(path).fileName());
        if (order.stamp == stamp) {
            sequence = std::max(sequence, order.sequence + 1);
        }
    }
    const QString suffix = sequence == 0 ? QString() : QStringLiteral("-%1").arg(sequence);
    return QDir(backupDir()).filePath(QStringLiteral("layout-%1%2.db").arg(stamp, suffix));
}

bool WorkspaceRecoveryManager::preserveBeforeOverwrite(const QString& path, const QByteArray& bytes)
{
    // load() has usually quarantined these exact bytes already; do not store them twice.
    const QDir dir(quarantineDir());
    for (const QString& name : dir.entryList(QStringList{QStringLiteral("layout-*.corrupt")}, QDir::Files)) {
        if (readWhole(dir.filePath(name)) == bytes) {
            return true;
        }
    }
    RecoveryLoadResult scratch;
    return quarantine(path, scratch) && readWhole(scratch.quarantined.back()) == bytes;
}

bool WorkspaceRecoveryManager::writePreMigrationBackup(int fileSchema, const QByteArray& raw, QString& copyPath,
                                                      RecoveryLoadResult& result)
{
    if (!QDir().mkpath(backupDir())) {
        result.warnings.push_back(QStringLiteral("could not create backup folder for pre-migration copy"));
        return false;
    }
    const QString name = QStringLiteral("pre-migrate-v%1.db").arg(fileSchema);
    const QString dest = QDir(backupDir()).filePath(name);
    copyPath = dest;
    // Never replace an earlier pre-migration copy with different bytes: keep it, use a stamped name.
    if (readWhole(dest) != raw) {
        const QString stamped = QDir(backupDir()).filePath(
            QStringLiteral("pre-migrate-v%1-%2.db").arg(QString::number(fileSchema), timestampForNow()));
        const QString target = QFileInfo::exists(dest) ? stamped : dest;
        const QString temp = target + QStringLiteral(".tmp");
        QFile::remove(temp);
        QFile f(temp);
        const bool written = f.open(QIODevice::WriteOnly | QIODevice::Truncate)
                             && f.write(raw) == raw.size() && f.flush();
        f.close();
        if (!written || !QFile::rename(temp, target)) {
            QFile::remove(temp);
            result.warnings.push_back(QStringLiteral("could not write pre-migration copy %1").arg(target));
            return false;
        }
        copyPath = target;
    }
    if (readWhole(copyPath) != raw) { // read-back: no migration without a verified copy
        result.warnings.push_back(QStringLiteral("pre-migration copy %1 does not match").arg(copyPath));
        return false;
    }
    return true;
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
        // loadLayoutFile does not expose old-schema rows. The hook's registry key is the file's
        // schema version; it reads the pre-migration copy, never the original.
        QString copy;
        const std::optional<QByteArray> raw = readWhole(path);
        const int fileSchema = layoutFileSchema(path);
        for (const auto& [from, fn] : m_migrations) {
            if (from != fileSchema || !fn) {
                continue;
            }
            // Section 7: the pre-migration copy must exist before the hook runs. If it cannot be
            // written, do not migrate; the file falls through to quarantine below.
            if (!raw || !writePreMigrationBackup(fileSchema, *raw, copy, result)) {
                break;
            }
            LayoutSnapshot migrated;
            if (!fn(copy, migrated)) {
                break;
            }
            // Hook output is untrusted: it must survive the same serialize/parse check save() applies
            // (rejects duplicate keys and anything else the current schema cannot hold).
            if (validateSnapshot(migrated) != LoadStatus::Ok) {
                result.warnings.push_back(QStringLiteral("migration of %1 produced an invalid layout").arg(path));
                break;
            }
            out = std::move(migrated);
            result.warnings.push_back(QStringLiteral("migrated %1 from schema %2").arg(path).arg(fileSchema));
            return true;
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
        QStringList{QStringLiteral("layout-*.db")}, QDir::Files, QDir::Name);
    std::vector<QString> paths;
    paths.reserve(static_cast<std::size_t>(names.size()));
    for (const QString& n : names) {
        paths.push_back(QDir(backupDir()).filePath(n));
    }
    // By UTC timestamp, then by numeric suffix. A plain string sort would put "T.json" above "T-1.json".
    std::sort(paths.begin(), paths.end(), [](const QString& a, const QString& b) {
        const BackupOrder left = backupOrderOf(QFileInfo(a).fileName());
        const BackupOrder right = backupOrderOf(QFileInfo(b).fileName());
        return left.stamp != right.stamp ? left.stamp > right.stamp : left.sequence > right.sequence;
    });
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
    LayoutSnapshot lastKnownGood;
    const bool haveLastKnownGood = tryLoad(lastKnownGoodPath(), lastKnownGood, result);
    const std::optional<QByteArray> lkgBytes =
        haveLastKnownGood ? readWhole(lastKnownGoodPath()) : std::nullopt;
    const QDateTime lkgTime = QFileInfo(lastKnownGoodPath()).lastModified();
    for (const QString& backup : listBackupsNewestFirst()) {
        // With a usable last-known-good, only a different and later backup can beat it.
        if (haveLastKnownGood &&
            (readWhole(backup) == lkgBytes || QFileInfo(backup).lastModified() <= lkgTime)) {
            break;
        }
        if (tryLoad(backup, result.snapshot, result)) {
            result.source = LoadSource::Backup;
            result.warnings.push_back(QStringLiteral("loaded backup %1").arg(backup));
            return result;
        }
    }
    if (haveLastKnownGood) {
        result.snapshot = std::move(lastKnownGood);
        result.source = LoadSource::LastKnownGood;
        result.warnings.push_back(QStringLiteral("loaded last-known-good layout"));
        return result;
    }

    result.snapshot = LayoutSnapshot{};
    result.source = LoadSource::Empty;
    result.warnings.push_back(QStringLiteral("no valid layout found; starting empty"));
    return result;
}

} // namespace motiva::workspace
