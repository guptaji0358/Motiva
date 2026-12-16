#include "workspace/LayoutPersistence.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <tuple>
#include <unordered_set>

namespace motiva::workspace {

namespace {

QByteArray checksumOf(const QByteArray& canonicalBody)
{
    return QCryptographicHash::hash(canonicalBody, QCryptographicHash::Sha256).toHex();
}

QByteArray canonicalBody(const QJsonObject& body)
{
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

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

bool isIntegerInRange(const QJsonValue& v, int& out)
{
    if (!v.isDouble()) {
        return false;
    }
    const double d = v.toDouble();
    if (d != std::floor(d) || d < std::numeric_limits<int>::min() || d > std::numeric_limits<int>::max()) {
        return false;
    }
    out = static_cast<int>(d);
    return true;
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

QByteArray serializeLayout(const LayoutSnapshot& snapshot)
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

    QJsonObject top;
    top.insert(QStringLiteral("body"), body);
    top.insert(QStringLiteral("checksum"), QString::fromLatin1(checksumOf(canonicalBody(body))));
    return QJsonDocument(top).toJson(QJsonDocument::Compact);
}

LoadStatus parseLayout(const QByteArray& bytes, LayoutSnapshot& out)
{
    if (bytes.isEmpty()) {
        return LoadStatus::Empty;
    }

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return LoadStatus::Malformed;
    }
    const QJsonObject top = doc.object();
    const QJsonValue bodyValue = top.value(QStringLiteral("body"));
    const QJsonValue checksumValue = top.value(QStringLiteral("checksum"));
    if (!bodyValue.isObject() || !checksumValue.isString()) {
        return LoadStatus::Malformed;
    }
    const QJsonObject body = bodyValue.toObject();

    // Checksum over the canonical body. Re-serialising the parsed body gives the same bytes
    // because QJsonObject keeps keys sorted and both sides use QJsonDocument::Compact.
    const QByteArray expected = checksumOf(canonicalBody(body));
    if (checksumValue.toString().toLatin1().toLower() != expected) {
        return LoadStatus::ChecksumMismatch;
    }

    int schema = 0;
    if (!isIntegerInRange(body.value(QStringLiteral("schemaVersion")), schema)) {
        return LoadStatus::Malformed;
    }
    if (schema > kLayoutSchemaVersion) {
        return LoadStatus::SchemaTooNew;
    }
    if (schema < kLayoutSchemaVersion) {
        return LoadStatus::SchemaTooOld;
    }

    const QJsonValue itemsValue = body.value(QStringLiteral("items"));
    if (!itemsValue.isArray()) {
        return LoadStatus::Malformed;
    }

    LayoutSnapshot parsed;
    parsed.schemaVersion = schema;
    std::unordered_set<std::string> seenKeys;
    for (const QJsonValue& v : itemsValue.toArray()) {
        if (!v.isObject()) {
            return LoadStatus::Malformed;
        }
        const QJsonObject o = v.toObject();
        const QJsonValue keyValue = o.value(QStringLiteral("key"));
        if (!keyValue.isString()) {
            return LoadStatus::Malformed;
        }
        LayoutItem item;
        item.key = keyValue.toString().toStdString();
        if (!isIntegerInRange(o.value(QStringLiteral("x")), item.position.x) ||
            !isIntegerInRange(o.value(QStringLiteral("y")), item.position.y)) {
            return LoadStatus::Malformed;
        }
        if (!item.key.empty() && !seenKeys.insert(item.key).second) {
            return LoadStatus::DuplicateKey;
        }
        parsed.items.push_back(std::move(item));
    }

    out = std::move(parsed);
    return LoadStatus::Ok;
}

SaveStatus saveLayoutFile(const QString& path, const LayoutSnapshot& snapshot, SaveFault fault)
{
    // Validate with the reader itself, before anything on disk is touched.
    const QByteArray bytes = serializeLayout(snapshot);
    LayoutSnapshot reread;
    if (parseLayout(bytes, reread) != LoadStatus::Ok) {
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

    {
        QFile f(temp);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            return SaveStatus::TempWriteError;
        }
        if (fault == SaveFault::TornTempWrite) {
            f.write(bytes.constData(), bytes.size() / 2);
            f.close();
            return SaveStatus::InjectedFault; // torn temp is left behind, as after a real kill
        }
        if (f.write(bytes) != bytes.size() || !f.flush()) {
            f.close();
            QFile::remove(temp);
            return SaveStatus::TempWriteError;
        }
        f.close();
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
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        return LoadStatus::ReadError;
    }
    const QByteArray bytes = f.readAll();
    if (f.error() != QFileDevice::NoError) {
        return LoadStatus::ReadError;
    }
    return parseLayout(bytes, out);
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
