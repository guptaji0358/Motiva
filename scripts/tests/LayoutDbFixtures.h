#pragma once

// Test-only helpers to damage or hand-build layout databases. Temp folders only.
#include "workspace/LayoutPersistence.h"

#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <QTemporaryDir>

namespace layoutfx {

inline QByteArray readFile(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

inline bool writeFile(const QString& path, const QByteArray& bytes)
{
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(bytes) == bytes.size();
}

// Runs the statements in order against the database at `path` (created if missing).
inline bool runSql(const QString& path, const QStringList& statements)
{
    const QString name = QStringLiteral("layout-fixture");
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
        db.setDatabaseName(path);
        ok = db.open();
        QSqlQuery q(db);
        for (const QString& s : statements) {
            ok = ok && q.exec(s);
        }
        q.finish();
        db.close();
    }
    QSqlDatabase::removeDatabase(name);
    return ok;
}

// Database bytes of `snapshot` exactly as saveLayoutFile writes them.
inline QByteArray layoutBytes(const motiva::workspace::LayoutSnapshot& snapshot)
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("fixture.db"));
    return motiva::workspace::saveLayoutFile(path, snapshot) == motiva::workspace::SaveStatus::Ok ? readFile(path)
                                                                                                 : QByteArray();
}

// `base` with the statements applied.
inline QByteArray altered(const QByteArray& base, const QStringList& statements)
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("fixture.db"));
    return writeFile(path, base) && runSql(path, statements) ? readFile(path) : QByteArray();
}

inline QString setChecksum(const motiva::workspace::LayoutSnapshot& snapshot)
{
    return QStringLiteral("UPDATE layout_meta SET value = '%1' WHERE name = 'checksum'")
        .arg(QString::fromLatin1(motiva::workspace::layoutChecksum(snapshot)));
}

// A correctly checksummed database at another schema version.
inline QByteArray atSchema(const motiva::workspace::LayoutSnapshot& snapshot, int version)
{
    motiva::workspace::LayoutSnapshot s = snapshot;
    s.schemaVersion = version;
    return altered(layoutBytes(snapshot),
                   {QStringLiteral("PRAGMA user_version = %1").arg(version), setChecksum(s)});
}

inline motiva::workspace::LoadStatus loadBytes(const QByteArray& bytes, motiva::workspace::LayoutSnapshot& out)
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("fixture.db"));
    writeFile(path, bytes);
    return motiva::workspace::loadLayoutFile(path, out);
}

} // namespace layoutfx
