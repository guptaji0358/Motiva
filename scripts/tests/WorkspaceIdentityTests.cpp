#include "workspace/IdentityResolver.h"

#include <QtTest>

using namespace motiva::workspace;

namespace {

ShellItemIdentity fileItem(const QString& path, const QString& target = QString())
{
    return ShellItemIdentity{path, target, ItemType::File};
}

} // namespace

class WorkspaceIdentityTests : public QObject {
    Q_OBJECT
private slots:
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
    void renameUniqueByTarget();
    void renameUniqueByFolder();
    void renameAmbiguousWhenTwoCandidates();
    void renameNoCandidate();
    void renameTypeMustMatch();
    void renameOldKeyStillPresentIsNotRename();
    void renameDuplicateNewKeysNeverMatch();
    void renameEmptyTargetDoesNotMatchEmpty();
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

void WorkspaceIdentityTests::renameUniqueByTarget()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\Old name.lnk", "D:\\Apps\\app.exe")),
                          fileItem("C:\\Desk\\Old name.lnk", "D:\\Apps\\app.exe")};
    const QList<ShellItemIdentity> fresh{
        fileItem("C:\\Desk\\New name.lnk", "d:\\apps\\APP.exe"),
        fileItem("E:\\Other\\Unrelated.lnk", "D:\\Other\\x.exe"),
    };
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>());
    QCOMPARE(r.status, RenameStatus::Unique);
    QCOMPARE(r.candidateIndex, 0);
}

void WorkspaceIdentityTests::renameUniqueByFolder()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), fileItem("C:\\Desk\\a.txt")};
    const QList<ShellItemIdentity> fresh{
        fileItem("C:\\Elsewhere\\b.txt"),
        fileItem("c:\\desk\\renamed.txt"),
    };
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>());
    QCOMPARE(r.status, RenameStatus::Unique);
    QCOMPARE(r.candidateIndex, 1);
}

void WorkspaceIdentityTests::renameAmbiguousWhenTwoCandidates()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), fileItem("C:\\Desk\\a.txt")};
    const QList<ShellItemIdentity> fresh{
        fileItem("C:\\Desk\\x.txt"),
        fileItem("C:\\Desk\\y.txt"),
    };
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>());
    QCOMPARE(r.status, RenameStatus::Ambiguous);
    QCOMPARE(r.candidateIndex, -1);
    QCOMPARE(r.candidates.size(), 2);
}

void WorkspaceIdentityTests::renameNoCandidate()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt", "D:\\t.exe")),
                          fileItem("C:\\Desk\\a.txt", "D:\\t.exe")};
    const QList<ShellItemIdentity> fresh{fileItem("E:\\Other\\zzz.txt", "F:\\q.exe")};
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>());
    QCOMPARE(r.status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameTypeMustMatch()
{
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a")), fileItem("C:\\Desk\\a")};
    const QList<ShellItemIdentity> fresh{
        ShellItemIdentity{"C:\\Desk\\b", QString(), ItemType::Folder},
    };
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameOldKeyStillPresentIsNotRename()
{
    const QString oldKey = identityKey(fileItem("C:\\Desk\\a.txt"));
    KnownItemIdentity old{oldKey, fileItem("C:\\Desk\\a.txt")};
    const QList<ShellItemIdentity> fresh{fileItem("C:\\Desk\\b.txt")};
    const RenameResult r = findRenameCandidate(old, fresh, QSet<QString>{oldKey});
    QCOMPARE(r.status, RenameStatus::OldKeyStillPresent);
}

void WorkspaceIdentityTests::renameDuplicateNewKeysNeverMatch()
{
    // Two new items with the same key cannot be told apart, so neither is a candidate.
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), fileItem("C:\\Desk\\a.txt")};
    const QList<ShellItemIdentity> fresh{
        fileItem("C:\\Desk\\same.txt"),
        fileItem("c:/desk/SAME.txt"),
    };
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

void WorkspaceIdentityTests::renameEmptyTargetDoesNotMatchEmpty()
{
    // Missing target paths must not match each other; only the folder rule applies.
    KnownItemIdentity old{identityKey(fileItem("C:\\Desk\\a.txt")), fileItem("C:\\Desk\\a.txt")};
    const QList<ShellItemIdentity> fresh{fileItem("C:\\Other\\b.txt", QString())};
    QCOMPARE(findRenameCandidate(old, fresh, QSet<QString>()).status, RenameStatus::NoCandidate);
}

QTEST_APPLESS_MAIN(WorkspaceIdentityTests)
#include "WorkspaceIdentityTests.moc"
