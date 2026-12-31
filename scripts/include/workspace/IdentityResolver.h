#pragma once

// Identity keys and rename candidates for shell items (M02-T05, D-007, D-014).
// Pure logic: Qt Core string and hash only. No Qt widgets, no Win32, no COM, no I/O.
//
// Key rule (DATA_MODEL §Identity):
//   key = "k-" + lowercase_hex(SHA-256(normalize(parsingName) + "|" + typeTag))
// Normalization:
//   - trim surrounding whitespace; remove ONE pair of surrounding double quotes
//     (command-line quoting, not part of the path);
//   - Unicode NFC, then Unicode lower-case;
//   - '/' becomes '\'; runs of separators collapse to one; a trailing separator is removed
//     unless the path is a drive root such as "c:\".
// Commas, apostrophes and other punctuation inside a name are kept as-is: the hash input
// has a fixed "|" separator and Windows paths cannot contain '|', so no ambiguity arises.
//
// Rename rule (DATA_MODEL §Identity, conflict rule O-T06-2, user decision 2026-12-31):
//   A previously known key that is no longer present is matched to a new item only by NTFS file
//   ID equality: exactly one unmatched new item of the same type has the same non-empty fileId.
//   Path, folder and target never match. No ID, a different ID, or several equal IDs (hard links)
//   give no match: the caller keeps the old item as missing and reports it. No dialog.
//   Keys that occur more than once in one observation are ambiguous and never match.

#include <QList>
#include <QSet>
#include <QString>

namespace motiva::workspace {

enum class ItemType { File, Folder, Shortcut, Unknown };

// Stable tag used in the hash input. Unknown has its own tag so it never equals a real type.
QString itemTypeTag(ItemType type);

// One item seen in the shell (or stored in the layout). Strings are raw, not normalized.
struct ShellItemIdentity {
    QString parsingName;   // full path of the source file or shortcut
    QString targetPath;    // resolved .lnk target for matching only; empty if unknown
    ItemType type = ItemType::Unknown;
    // NTFS file ID as an opaque token; empty if unknown. It must include the volume serial number,
    // because a file ID is only unique per volume. Compared exactly; not part of the key.
    QString fileId;
};

// A previously stored item whose key may need a rename match.
struct KnownItemIdentity {
    QString key;           // stored key, e.g. "k-ab12..."
    ShellItemIdentity last; // last known identity (lastKnownParsingName etc.)
};

// Normalized parsing name used as key input and for comparisons.
QString normalizeParsingName(const QString& raw);

// Normalized target or folder comparison value (same rules as normalizeParsingName).
QString normalizePathForMatch(const QString& raw);

// Parent folder of a normalized path ("" if none). Input must already be normalized.
QString parentFolderOf(const QString& normalizedPath);

// Name to identify a shell item by. Items without a file-system path (Recycle Bin, This PC) have
// none unless `includeVirtual`, which makes their shell parsing name ("::{CLSID}") count.
QString identityNameFor(const QString& fsPath, const QString& parsingName, bool includeVirtual);

// Stable key for an item. Always "k-" followed by 64 lowercase hex characters.
QString identityKey(const ShellItemIdentity& item);

// Keys that occur more than once in `items` (ambiguous; must not be auto-matched).
QSet<QString> duplicateKeys(const QList<ShellItemIdentity>& items);

enum class RenameStatus {
    Unique,            // exactly one candidate: `candidateIndex` is valid
    NoCandidate,       // nothing matches
    Ambiguous,         // more than one candidate: no match; report, do not ask
    OldKeyStillPresent // old key is still observed, so it is not a rename at all
};

struct RenameResult {
    RenameStatus status = RenameStatus::NoCandidate;
    int candidateIndex = -1;   // index into `unmatchedNew` when status == Unique
    QList<int> candidates;     // all candidate indexes (diagnostics and reporting)
};

// Finds the rename candidate for `missing` among `unmatchedNew`.
// `currentKeys` are keys observed now (including keys of items that matched normally).
RenameResult findRenameCandidate(const KnownItemIdentity& missing,
                                 const QList<ShellItemIdentity>& unmatchedNew,
                                 const QSet<QString>& currentKeys);

} // namespace motiva::workspace
