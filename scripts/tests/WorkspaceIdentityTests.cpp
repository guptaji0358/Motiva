#include "workspace/IdentityResolver.h"

#include <QtTest>

using namespace motiva::workspace;

namespace {

ShellItemIdentity fileItem(const QString& path, const QString& target = QString())
{
    return ShellItemIdentity{path, target, ItemType::File};
}

ShellItemIdentity idItem(const QString& path, const QString& fileId, ItemType type = ItemType::File)
{
    return ShellItemIdentity{path, QString(), type, fileId};
}

} // namespace

class WorkspaceIdentityTests : public QObject {
    Q_OBJECT
private slots:
    void virtualItemNameIsOptIn()
    {
        const QString clsid = QStringLiteral("::{645FF040-5081-101B-9F08-00AA002F954E}");
        QVERIFY(identityNameFor(QString(), clsid, false).isEmpty());
        QCOMPARE(identityNameFor(QString(), clsid, true), clsid);
        // A file path always wins, so existing keys do not change.
        QCOMPARE(identityNameFor(QStringLiteral("C:/a.txt"), clsid, true), QStringLiteral("C:/a.txt"));
        QCOMPARE(identityKey({clsid, QString(), ItemType::Folder}),
                 identityKey({clsid.toLower(), QString(), ItemType::Folder}));
    }
    // Normalization
    void normalizeLowercasesAndTrims();
    void normalizeUnicodeNfcAndCase();
    void normalizeKeepsCommasAndApostrophes();
    void normalizeStripsOneSurroundingQuotePair();
    void normalizeKeepsInnerQuotes();
    void normalizeSeparatorsCollapseAndTrim();
    void normalizeKeepsDriveRootAndUnc();

    // Keys
    void keyFormatIsPrefixedHex();
    void keyStableAcrossSpellingVariants();
    void keyDiffersByType();
    void keyDiffersForSameNameInOtherFolder();
    void keyUnicodeNfcAndNfdMatch();
    void keyCommaAndQuoteNamesAreDistinct();

    // Duplicates
    void duplicateKeysDetected();
    void duplicateKeysEmptyWhenUnique();

    // Rename candidates
    void renameMatchesByFileId();
    void renameSameFolderOrTargetWithoutIdNeverMatches();
    void renameDifferentIdNeverMatches();
    void renameAmbiguousWhenTwoCandidates();
    void renameNoCandidate();
    void renameTypeMustMatch();
    void renameOldKeyStillPresentIsNotRename();
    void renameDuplicateNewKeysNeverMatch();
    void renameEmptyIdDoesNotMatchEmpty();
};

void WorkspaceIdentityTests::normalizeLowercasesAndTrims()
{
    QCOMPARE(normalizeParsingName("  C:\\Users\\Ann\\Notes.LNK  "), QString("c:\\users\\ann\\notes.lnk"));
}

void WorkspaceIdentityTests::normalizeUnicodeNfcAndCase()
{
    // Upper-case accented letters fold to lower case; Unicode case mapping, not ASCII only.
    QCOMPARE(normalizeParsingName(QStringLiteral("C:\\Ärger\\ÉTÉ.txt")),
             QStringLiteral("c:\\ärger\\été.txt"));
}

void WorkspaceIdentityTests::normalizeKeepsCommasAndApostrophes()
{
    QCOMPARE(normalizeParsingName(QStringLiteral("C:\\Docs\\Smith, John's notes.lnk")),
             QStringLiteral("c:\\docs\\smith, john's notes.lnk"));
}

void WorkspaceIdentityTests::normalizeStripsOneSurroundingQuotePair()
{
    QCOMPARE(normalizeParsingName(QStringLiteral("\"C:\\Program Files\\App\\app.exe\"")),
             QStringLiteral("c:\\program files\\app\\app.exe"));
    // Only one pair is removed; a doubly quoted value keeps the inner quote.
    QCOMPARE(normalizeParsingName(QStringLiteral("\"\"x\"\"")), QStringLiteral("\"x\""));
}

void WorkspaceIdentityTests::normalizeKeepsInnerQuotes()
{
    QCOMPARE(normalizeParsingName(QStringLiteral("C:\\a\\say \"hi\".txt")),
             QStringLiteral("c:\\a\\say \"hi\".txt"));
}

void WorkspaceIdentityTests::normalizeSeparatorsCollapseAndTrim()
{
    QCOMPARE(normalizeParsingName(QStringLiteral("C:/Users//Ann\\\\Desk\\")),
             QStringLiteral("c:\\users\\ann\\desk"));
}

void WorkspaceIdentityTests::normalizeKeepsDriveRootAndUnc()
{
    QCOMPARE(normalizeParsingName(QStringLiteral("C:\\")), QStringLiteral("c:\\"));
    QCOMPARE(normalizeParsingName(QStringLiteral("\\\\Server\\Share\\")),
             QStringLiteral("\\\\server\\share"));
}

void WorkspaceIdentityTests::keyFormatIsPrefixedHex()
{
    const QString key = identityKey(fileItem("C:\\a\\b.txt"));
    QCOMPARE(key.size(), 2 + 64);
    QVERIFY(key.startsWith(QStringLiteral("k-")));
    for (int i = 2; i < key.size(); ++i) {
        QVERIFY(QString("0123456789abcdef").contains(key.at(i)));
    }
}

void WorkspaceIdentityTests::keyStableAcrossSpellingVariants()
{
    const QString a = identityKey(fileItem("C:\\Users\\Ann\\Notes.txt"));
    const QString b = identityKey(fileItem("  \"c:/users/ann/notes.TXT\"  "));
    QCOMPARE(a, b);
}

void WorkspaceIdentityTests::keyDiffersByType()
{
    const QString f = identityKey(ShellItemIdentity{"C:\\a\\x", QString(), ItemType::File});
    const QString d = identityKey(ShellItemIdentity{"C:\\a\\x", QString(), ItemType::Folder});
    QVERIFY(f != d);
}

void WorkspaceIdentityTests::keyDiffersForSameNameInOtherFolder()
{
    // Two shortcuts both shown as "Notes" must get different keys (DATA_MODEL §Identity).
    const QString a = identityKey(fileItem("C:\\Users\\Ann\\Desktop\\Notes.lnk"));
    const QString b = identityKey(fileItem("C:\\Users\\Bob\\Desktop\\Notes.lnk"));
    QVERIFY(a != b);
}

void WorkspaceIdentityTests::keyUnicodeNfcAndNfdMatch()
{
    // "é" as one code point (NFC) and as "e" + combining acute (NFD) must give one key.
    const QString nfc = QStringLiteral("C:\\Café\\menu.txt");
    const QString nfd = QStringLiteral("C:\\Cafe\u0301\\menu.txt");
    QCOMPARE(identityKey(fileItem(nfc)), identityKey(fileItem(nfd)));
}

void WorkspaceIdentityTests::keyCommaAndQuoteNamesAreDistinct()
{
    const QString comma = identityKey(fileItem("C:\\a\\a, b.lnk"));
    const QString plain = identityKey(fileItem("C:\\a\\a b.lnk"));
    const QString quoted = identityKey(fileItem("C:\\a\\\"a b\".lnk"));
    QVERIFY(comma != plain);
    QVERIFY(quoted != plain);
    QVERIFY(comma != quoted);
}

void WorkspaceIdentityTests::duplicateKeysDetected()
{
    const QList<ShellItemIdentity> items{
        fileItem("C:\\Desk\\Notes.lnk"),
        fileItem("c:/desk/notes.LNK"),   // same key after normalization
        fileItem("C:\\Desk\\Other.lnk"),
    };
    const QSet<QString> dupes = duplicateKeys(items);
    QCOMPARE(dupes.size(), 1);
    QVERIFY(dupes.contains(identityKey(items.at(0))));
}

void WorkspaceIdentityTests::duplicateKeysEmptyWhenUnique()
{
    const QList<ShellItemIdentity> items{fileItem("C:\\a"), fileItem("C:\\b")};
    QVERIFY(duplicateKeys(items).isEmpty());
}

void WorkspaceIdentityTests::renameMatchesByFileId()
{
    // Other folder, other name: only the file ID links them.
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), idItem("C:\\Desk\\a.txt", "v1:42")};
    const QList<ShellItemIdentity> fresh{
        idItem("C:\\Desk\\b.txt", "v1:7"),
        idItem("E:\\Other\\renamed.txt", "v1:42"),
    };
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>());
    QCOMPARE(r.status, RenameStatus::Unique);
    QCOMPARE(r.candidateIndex, 1);
}

void WorkspaceIdentityTests::renameSameFolderOrTargetWithoutIdNeverMatches()
{
    const ShellItemIdentity last = fileItem("C:\\Desk\\Old.lnk", "D:\\Apps\\app.exe");
    KnownItemIdentity old{identityKey(last), last};
    const QList<ShellItemIdentity> fresh{fileItem("C:\\Desk\\New.lnk", "D:\\Apps\\app.exe")};
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameDifferentIdNeverMatches()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), idItem("C:\\Desk\\a.txt", "v1:42")};
    const QList<ShellItemIdentity> fresh{idItem("C:\\Desk\\b.txt", "v1:43")};
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameAmbiguousWhenTwoCandidates()
{
    // Hard links share one file ID, so the new name cannot be chosen.
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), idItem("C:\\Desk\\a.txt", "v1:42")};
    const QList<ShellItemIdentity> fresh{
        idItem("C:\\Desk\\x.txt", "v1:42"),
        idItem("C:\\Desk\\y.txt", "v1:42"),
    };
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>());
    QCOMPARE(r.status, RenameStatus::Ambiguous);
    QCOMPARE(r.candidateIndex, -1);
    QCOMPARE(r.candidates.size(), 2);
}

void WorkspaceIdentityTests::renameNoCandidate()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), idItem("C:\\Desk\\a.txt", "v1:42")};
    QCOMPARE(findRenameCandidate(old, {}, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameTypeMustMatch()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a")), idItem("C:\\Desk\\a", "v1:42")};
    const QList<ShellItemIdentity> fresh{idItem("C:\\Desk\\b", "v1:42", ItemType::Folder)};
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameOldKeyStillPresentIsNotRename()
{
    const QString oldKey = identityKey(fileItem("C:\\Desk\\a.txt"));
    KnownItemIdentity old{oldKey, idItem("C:\\Desk\\a.txt", "v1:42")};
    const QList<ShellItemIdentity> fresh{idItem("C:\\Desk\\b.txt", "v1:42")};
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>{oldKey});
    QCOMPARE(r.status, RenameStatus::OldKeyStillPresent);
}

void WorkspaceIdentityTests::renameDuplicateNewKeysNeverMatch()
{
    // Two new items with the same key cannot be told apart, so neither is a candidate.
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), idItem("C:\\Desk\\a.txt", "v1:42")};
    const QList<ShellItemIdentity> fresh{
        idItem("C:\\Desk\\same.txt", "v1:42"),
        idItem("c:/desk/SAME.txt", "v1:42"),
    };
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameEmptyIdDoesNotMatchEmpty()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), fileItem("C:\\Desk\\a.txt")};
    const QList<ShellItemIdentity> fresh{fileItem("C:\\Desk\\b.txt")};
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

QTEST_APPLESS_MAIN(WorkspaceIdentityTests)
#include "WorkspaceIdentityTests.moc"
