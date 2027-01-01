#include "workspace/LayoutPersistence.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <tuple>
#include <unordered_set>

namespace motiva::workspace {

namespace {

// Replaces `target` with `temp` without ever leaving `target` partially written.
// On Windows QFile::rename does not overwrite, so the old file is moved aside first.
// If the second move fails, the old file is moved back.
SaveStatus swapIntoPlace(const QString& temp, const QString& target, SaveFault fault)
{
    if (fault == SaveFault::DuringSwap) {
        return SaveStatus::InjectedFault;
    }
    if (!QFile::exists(target)) {
        return QFile::rename(temp, target) ? SaveStatus::Ok : SaveStatus::CommitError;
    }

    const QString backup = target + QStringLiteral(".bak");
    QFile::remove(backup); // stale backup from an earlier interrupted swap
    if (!QFile::rename(target, backup)) {
        return SaveStatus::CommitError;
    }
    if (!QFile::rename(temp, target)) {
        QFile::rename(backup, target); // restore the previous complete file
        return SaveStatus::CommitError;
    }
    QFile::remove(backup);
    return SaveStatus::Ok;
}

// One short-lived connection, removed again on destruction (same pattern as LibraryDatabase).
class Connection {
public:
    Connection(const QString& path, bool readOnly)
        : m_name(QStringLiteral("motiva-layout-") + QUuid::createUuid().toString(QUuid::WithoutBraces))
    {
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
        m_db.setDatabaseName(path);
        m_db.setConnectOptions(readOnly ? QStringLiteral("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=500")
                                        : QStringLiteral("QSQLITE_BUSY_TIMEOUT=3000"));
    }
    ~Connection()
    {
        m_db.close();
        m_db = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_name);
    }
    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    bool open() { return m_db.open(); }
    QSqlDatabase& db() { return m_db; }

    bool pragmaInt(const char* name, int& out)
    {
        QSqlQuery q(m_db);
        if (!q.exec(QStringLiteral("PRAGMA %1").arg(QLatin1String(name))) || !q.next()) {
            return false;
        }
        out = q.value(0).toInt();
        return true;
    }

    bool quickCheckOk()
    {
        QSqlQuery q(m_db);
        return q.exec(QStringLiteral("PRAGMA quick_check")) && q.next() && q.value(0).toString() == QLatin1String("ok");
    }

private:
    QString m_name;
    QSqlDatabase m_db;
};

// Writes a complete layout database into the (empty) file at `path`, in one transaction.
bool writeDatabase(const QString& path, const LayoutSnapshot& snapshot)
{
    Connection c(path, false);
    if (!c.open()) {
        return false;
    }
    QSqlQuery q(c.db());
    // Rollback journal and full sync, as for the .mtv library: one complete file at rest.
    if (!q.exec(QStringLiteral("PRAGMA journal_mode = DELETE")) || !q.exec(QStringLiteral("PRAGMA synchronous = FULL")) ||
        !c.db().transaction()) {
        return false;
    }
    bool ok = q.exec(QStringLiteral("PRAGMA application_id = %1").arg(kLayoutApplicationId))
              && q.exec(QStringLiteral("PRAGMA user_version = %1").arg(snapshot.schemaVersion))
              && q.exec(QStringLiteral("CREATE TABLE layout_items(seq INTEGER PRIMARY KEY, item_key TEXT NOT NULL, "
                                       "x INTEGER NOT NULL, y INTEGER NOT NULL)"))
              && q.exec(QStringLiteral("CREATE TABLE layout_meta(name TEXT PRIMARY KEY, value TEXT NOT NULL)"))
              && q.prepare(QStringLiteral("INSERT INTO layout_items(seq, item_key, x, y) VALUES(?, ?, ?, ?)"));
    int seq = 0;
    for (const LayoutItem& item : snapshot.items) {
        if (!ok) {
            break;
        }
        q.bindValue(0, seq++);
        // An empty std::string must not bind as NULL.
        q.bindValue(1, item.key.empty() ? QString(QLatin1String("")) : QString::fromStdString(item.key));
        q.bindValue(2, item.position.x);
        q.bindValue(3, item.position.y);
        ok = q.exec();
    }
    if (ok) {
        ok = q.prepare(QStringLiteral("INSERT INTO layout_meta(name, value) VALUES('checksum', ?)"));
        q.bindValue(0, QString::fromLatin1(layoutChecksum(snapshot)));
        ok = ok && q.exec();
    }
    q.finish();
    if (ok && c.db().commit()) {
        return true;
    }
    c.db().rollback();
    return false;
}

LoadStatus readRows(Connection& c, LayoutSnapshot& out, QByteArray& checksum)
{
    QSqlQuery q(c.db());
    q.setForwardOnly(true);
    if (!q.exec(QStringLiteral("SELECT item_key, x, y, typeof(item_key), typeof(x), typeof(y) "
                               "FROM layout_items ORDER BY seq"))) {
        return LoadStatus::Malformed;
    }
    while (q.next()) {
        if (q.value(3).toString() != QLatin1String("text") || q.value(4).toString() != QLatin1String("integer") ||
            q.value(5).toString() != QLatin1String("integer")) {
            return LoadStatus::Malformed;
        }
        const qlonglong x = q.value(1).toLongLong();
        const qlonglong y = q.value(2).toLongLong();
        constexpr qlonglong lo = std::numeric_limits<int>::min();
        constexpr qlonglong hi = std::numeric_limits<int>::max();
        if (x < lo || x > hi || y < lo || y > hi) {
            return LoadStatus::Malformed;
        }
        out.items.push_back(LayoutItem{q.value(0).toString().toStdString(),
                                       WorkspacePoint{static_cast<int>(x), static_cast<int>(y)}});
    }
    if (q.lastError().isValid()) {
        return LoadStatus::Malformed; // a damaged page met part-way through the rows
    }
    if (!q.exec(QStringLiteral("SELECT value FROM layout_meta WHERE name = 'checksum'")) || !q.next()) {
        return LoadStatus::Malformed;
    }
    checksum = q.value(0).toString().toLatin1();
    return LoadStatus::Ok;
}

} // namespace

const char* toString(LoadStatus s)
{
    switch (s) {
    case LoadStatus::Ok: return "Ok";
    case LoadStatus::NotFound: return "NotFound";
    case LoadStatus::ReadError: return "ReadError";
    case LoadStatus::Empty: return "Empty";
    case LoadStatus::Malformed: return "Malformed";
    case LoadStatus::ChecksumMismatch: return "ChecksumMismatch";
    case LoadStatus::SchemaTooNew: return "SchemaTooNew";
    case LoadStatus::SchemaTooOld: return "SchemaTooOld";
    case LoadStatus::DuplicateKey: return "DuplicateKey";
    }
    return "Unknown";
}

const char* toString(SaveStatus s)
{
    switch (s) {
    case SaveStatus::Ok: return "Ok";
    case SaveStatus::CreateDirError: return "CreateDirError";
    case SaveStatus::TargetReadOnly: return "TargetReadOnly";
    case SaveStatus::TempWriteError: return "TempWriteError";
    case SaveStatus::CommitError: return "CommitError";
    case SaveStatus::InjectedFault: return "InjectedFault";
    case SaveStatus::InvalidSnapshot: return "InvalidSnapshot";
    case SaveStatus::TargetSchemaTooNew: return "TargetSchemaTooNew";
    case SaveStatus::QuarantineError: return "QuarantineError";
    case SaveStatus::RecoveryPointError: return "RecoveryPointError";
    }
    return "Unknown";
}

QByteArray layoutChecksum(const LayoutSnapshot& snapshot)
{
    QJsonArray items;
    for (const LayoutItem& item : snapshot.items) {
        QJsonObject o;
        o.insert(QStringLiteral("key"), QString::fromUtf8(item.key.data(), static_cast<qsizetype>(item.key.size())));
        o.insert(QStringLiteral("x"), item.position.x);
        o.insert(QStringLiteral("y"), item.position.y);
        items.append(o);
    }
    QJsonObject body;
    body.insert(QStringLiteral("items"), items);
    body.insert(QStringLiteral("schemaVersion"), snapshot.schemaVersion);
    return QCryptographicHash::hash(QJsonDocument(body).toJson(QJsonDocument::Compact), QCryptographicHash::Sha256).toHex();
}

LoadStatus validateSnapshot(const LayoutSnapshot& snapshot)
{
    if (snapshot.schemaVersion > kLayoutSchemaVersion) {
        return LoadStatus::SchemaTooNew;
    }
    if (snapshot.schemaVersion < kLayoutSchemaVersion) {
        return LoadStatus::SchemaTooOld;
    }
    std::unordered_set<std::string> seenKeys;
    for (const LayoutItem& item : snapshot.items) {
        if (!item.key.empty() && !seenKeys.insert(item.key).second) {
            return LoadStatus::DuplicateKey;
        }
    }
    return LoadStatus::Ok;
}

int layoutFileSchema(const QString& path)
{
    Connection c(path, true);
    int version = -1;
    return c.open() && c.pragmaInt("user_version", version) ? version : -1;
}

SaveStatus saveLayoutFile(const QString& path, const LayoutSnapshot& snapshot, SaveFault fault)
{
    // Validate before anything on disk is touched.
    if (validateSnapshot(snapshot) != LoadStatus::Ok) {
        return SaveStatus::InvalidSnapshot;
    }

    const QFileInfo info(path);
    const QDir dir = info.absoluteDir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return SaveStatus::CreateDirError;
    }
    if (info.exists() && !info.isWritable()) {
        return SaveStatus::TargetReadOnly;
    }

    const QString temp = path + QStringLiteral(".tmp");
    // A journal left by a killed write would be replayed into the new database.
    QFile::remove(temp + QStringLiteral("-journal"));
    {
        QFile f(temp);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return SaveStatus::TempWriteError;
        }
    }
    if (!writeDatabase(temp, snapshot)) {
        QFile::remove(temp);
        return SaveStatus::TempWriteError;
    }
    if (fault == SaveFault::TornTempWrite) {
        QFile f(temp);
        f.resize(f.size() / 2);
        return SaveStatus::InjectedFault; // torn temp is left behind, as after a real kill
    }

    // Read-back before the swap: what is on disk must be what was asked for.
    LayoutSnapshot reread;
    if (loadLayoutFile(temp, reread) != LoadStatus::Ok || layoutChecksum(reread) != layoutChecksum(snapshot)) {
        QFile::remove(temp);
        return SaveStatus::TempWriteError;
    }

    if (fault == SaveFault::AfterTempWrite) {
        return SaveStatus::InjectedFault; // complete temp left behind, target untouched
    }

    const SaveStatus swap = swapIntoPlace(temp, path, fault);
    if (swap != SaveStatus::Ok) {
        QFile::remove(temp);
        return swap == SaveStatus::InjectedFault ? SaveStatus::InjectedFault : SaveStatus::CommitError;
    }
    return SaveStatus::Ok;
}

LoadStatus loadLayoutFile(const QString& path, LayoutSnapshot& out)
{
    const QFileInfo info(path);
    if (!info.exists()) {
        return LoadStatus::NotFound;
    }
    {
        // Tell "cannot be read" apart from "not a database": SQLite reports both as a failed query.
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            return LoadStatus::ReadError;
        }
        const QByteArray head = f.read(1);
        if (f.error() != QFileDevice::NoError) {
            return LoadStatus::ReadError;
        }
        if (head.isEmpty()) {
            return LoadStatus::Empty;
        }
    }

    Connection c(path, true);
    int appId = 0;
    int version = 0;
    if (!c.open() || !c.pragmaInt("application_id", appId) || appId != kLayoutApplicationId ||
        !c.quickCheckOk() || !c.pragmaInt("user_version", version)) {
        return LoadStatus::Malformed;
    }

    LayoutSnapshot parsed;
    QByteArray stored;
    const LoadStatus rows = readRows(c, parsed, stored);
    if (version != kLayoutSchemaVersion) {
        // A file whose rows still verify as the current schema has a damaged version field,
        // not a different schema.
        parsed.schemaVersion = kLayoutSchemaVersion;
        if (rows == LoadStatus::Ok && stored == layoutChecksum(parsed)) {
            return LoadStatus::ChecksumMismatch;
        }
        return version > kLayoutSchemaVersion ? LoadStatus::SchemaTooNew : LoadStatus::SchemaTooOld;
    }
    if (rows != LoadStatus::Ok) {
        return rows;
    }
    parsed.schemaVersion = version;
    if (stored != layoutChecksum(parsed)) {
        return LoadStatus::ChecksumMismatch;
    }
    const LoadStatus valid = validateSnapshot(parsed);
    if (valid != LoadStatus::Ok) {
        return valid;
    }
    out = std::move(parsed);
    return LoadStatus::Ok;
}

LayoutSnapshot snapshotOf(const WorkspaceModel& model)
{
    LayoutSnapshot snap;
    for (const WorkspaceItem& item : model.items()) {
        snap.items.push_back(LayoutItem{item.key, item.position});
    }
    std::stable_sort(snap.items.begin(), snap.items.end(), [](const LayoutItem& a, const LayoutItem& b) {
        return std::tie(a.key, a.position.x, a.position.y) < std::tie(b.key, b.position.x, b.position.y);
    });
    return snap;
}

ModelError applySnapshot(const LayoutSnapshot& snapshot, WorkspaceModel& model, ApplyResult* result)
{
    std::set<std::string> keys;
    for (const LayoutItem& item : snapshot.items) {
        if (!item.key.empty() && !keys.insert(item.key).second) {
            return ModelError::DuplicateItemKey;
        }
    }

    ApplyResult local;
    for (const LayoutItem& item : snapshot.items) {
        ItemId id = 0;
        const ModelError err = model.addItem(item.key, item.position, id);
        if (err != ModelError::None) {
            return err;
        }
        ++local.applied;
        if (!(model.item(id)->position == item.position)) {
            ++local.clamped;
        }
    }
    if (result) {
        *result = local;
    }
    return ModelError::None;
}

} // namespace motiva::workspace
