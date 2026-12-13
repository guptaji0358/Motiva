#include "workspace/IdentityResolver.h"

#include <QCryptographicHash>
#include <QHash>

namespace motiva::workspace {

namespace {

constexpr QChar kSep = QLatin1Char('\\');

} // namespace

QString itemTypeTag(ItemType type)
{
    switch (type) {
    case ItemType::File: return QStringLiteral("file");
    case ItemType::Folder: return QStringLiteral("folder");
    case ItemType::Shortcut: return QStringLiteral("shortcut");
    case ItemType::Unknown: break;
    }
    return QStringLiteral("unknown");
}

QString normalizeParsingName(const QString& raw)
{
    QString s = raw.trimmed();
    if (s.size() >= 2 && s.startsWith(QLatin1Char('"')) && s.endsWith(QLatin1Char('"'))) {
        s = s.mid(1, s.size() - 2).trimmed();
    }
    s = s.normalized(QString::NormalizationForm_C).toLower();
    s.replace(QLatin1Char('/'), kSep);

    // Keep a leading UNC prefix ("\\server\share") intact; collapse separator runs after it.
    const bool unc = s.startsWith(QStringLiteral("\\\\"));
    const int prefix = unc ? 2 : 0;
    QString out = s.left(prefix);
    for (int i = prefix; i < s.size(); ++i) {
        const QChar c = s.at(i);
        if (c == kSep && !out.isEmpty() && out.back() == kSep) {
            continue;
        }
        out.append(c);
    }

    // Strip a trailing separator, but keep a drive root such as "c:\".
    while (out.size() > 3 && out.endsWith(kSep)) {
        out.chop(1);
    }
    return out;
}

QString normalizePathForMatch(const QString& raw)
{
    return normalizeParsingName(raw);
}

QString parentFolderOf(const QString& normalizedPath)
{
    const int idx = normalizedPath.lastIndexOf(kSep);
    if (idx < 0) {
        return QString();
    }
    if (idx == 2 && normalizedPath.at(1) == QLatin1Char(':')) {
        return normalizedPath.left(3); // "c:\"
    }
    if (idx == 0) {
        return QString(kSep);
    }
    return normalizedPath.left(idx);
}

QString identityKey(const ShellItemIdentity& item)
{
    const QString input = normalizeParsingName(item.parsingName)
                          + QLatin1Char('|') + itemTypeTag(item.type);
    const QByteArray digest = QCryptographicHash::hash(input.toUtf8(), QCryptographicHash::Sha256);
    return QStringLiteral("k-") + QString::fromLatin1(digest.toHex());
}

QSet<QString> duplicateKeys(const QList<ShellItemIdentity>& items)
{
    QHash<QString, int> counts;
    counts.reserve(items.size());
    for (const ShellItemIdentity& item : items) {
        ++counts[identityKey(item)];
    }
    QSet<QString> dupes;
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it) {
        if (it.value() > 1) {
            dupes.insert(it.key());
        }
    }
    return dupes;
}

RenameResult findRenameCandidate(const KnownItemIdentity& missing,
                                 const QList<ShellItemIdentity>& unmatchedNew,
                                 const QSet<QString>& currentKeys)
{
    RenameResult result;
    if (currentKeys.contains(missing.key)) {
        result.status = RenameStatus::OldKeyStillPresent;
        return result;
    }

    const QString oldTarget = normalizePathForMatch(missing.last.targetPath);
    const QString oldParent = parentFolderOf(normalizePathForMatch(missing.last.parsingName));
    const QSet<QString> ambiguousNew = duplicateKeys(unmatchedNew);

    for (int i = 0; i < unmatchedNew.size(); ++i) {
        const ShellItemIdentity& cand = unmatchedNew.at(i);
        if (cand.type != missing.last.type) {
            continue;
        }
        if (ambiguousNew.contains(identityKey(cand))) {
            continue; // duplicate keys never auto-match
        }
        const QString newTarget = normalizePathForMatch(cand.targetPath);
        const QString newParent = parentFolderOf(normalizePathForMatch(cand.parsingName));
        const bool targetMatch = !oldTarget.isEmpty() && newTarget == oldTarget;
        const bool folderMatch = !oldParent.isEmpty() && newParent == oldParent;
        if (targetMatch || folderMatch) {
            result.candidates.append(i);
        }
    }

    if (result.candidates.isEmpty()) {
        result.status = RenameStatus::NoCandidate;
    } else if (result.candidates.size() == 1) {
        result.status = RenameStatus::Unique;
        result.candidateIndex = result.candidates.first();
    } else {
        result.status = RenameStatus::Ambiguous;
    }
    return result;
}

} // namespace motiva::workspace
