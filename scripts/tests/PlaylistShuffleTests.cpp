// Playlist Shuffle Mode: selection, eligibility, rounds and persistence,
// against the real PlaylistLibrary/PlaylistModel/LibraryDatabase/
// PlaylistRotation on temporary libraries. No wallpaper or desktop code runs.
#include "LibraryDatabase.h"
#include "PlaylistLibrary.h"
#include "PlaylistModel.h"
#include "PlaylistRotation.h"
#include "SettingsManager.h"

#include <QDir>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

// PlaylistLibrary/PlaylistRotation reference these; the tests never reach them
// (the legacy migration is marked done and no Windows-session check runs), so
// the real SettingsManager - and the user's settings - stay out of the test.
QStringList SettingsManager::playlistPaths() const { return {}; }
int SettingsManager::playlistCurrentIndex() const { return 0; }
bool SettingsManager::playlistEnabled() const { return false; }
bool SettingsManager::playlistRotateOnUnlock() const { return false; }
bool SettingsManager::playlistRotateOnWindowsStart() const { return false; }
bool SettingsManager::playlistRotateOnInterval() const { return false; }
int SettingsManager::playlistIntervalMinutes() const { return 30; }
void SettingsManager::clearLegacyPlaylistSettings() {}
qint64 SettingsManager::lastWindowsSessionStamp() const { return 0; }
void SettingsManager::setLastWindowsSessionStamp(qint64) {}

class PlaylistShuffleTests : public QObject {
    Q_OBJECT

    QTemporaryDir m_media;
    std::unique_ptr<PlaylistLibrary> m_library;

    QString image(const QString& name) {
        const QString path = QDir::toNativeSeparators(m_media.filePath(name));
        QImage img(4, 4, QImage::Format_RGB32);
        img.fill(Qt::red);
        img.save(path, "PNG");
        return path;
    }
    QString file(const QString& name) { // content is irrelevant for videos
        const QString path = QDir::toNativeSeparators(m_media.filePath(name));
        QFile f(path);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("not an image");
        }
        return path;
    }
    void reopen() {
        m_library = std::make_unique<PlaylistLibrary>(nullptr);
        m_library->open();
    }
    PlaylistModel* make(PlaylistType type, const QStringList& files) {
        const qint64 id = m_library->createPlaylist(QStringLiteral("P"), type);
        PlaylistModel* m = m_library->playlist(id);
        m->addFiles(files);
        return m;
    }
    QStringList images(int n) {
        QStringList out;
        for (int i = 0; i < n; ++i) {
            out << image(QStringLiteral("i%1.png").arg(i));
        }
        return out;
    }
    // Finishes the running round with Loop off; returns every item that was
    // current, the starting one included.
    static QStringList playRound(PlaylistModel* m) {
        QStringList seen{m->currentPath()};
        while (seen.size() <= m->count() && m->advance(false)) {
            seen << m->currentPath();
        }
        return seen;
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(QStringLiteral("MotivaShuffleTests"));
    }
    void init() {
        const QString path = LibraryDatabase::defaultLibraryPath();
        QVERIFY(path.contains(QStringLiteral("qttest"), Qt::CaseInsensitive));
        QFile::remove(path);
        {
            LibraryDatabase db;
            db.open(path);
            QVERIFY(db.setMeta(QStringLiteral("legacy_settings_migrated"), QStringLiteral("1")));
        }
        reopen();
        QVERIFY(m_library->isPersistent());
    }
    void cleanup() { m_library.reset(); }

    void offByDefaultAndSequential() {
        const QStringList files = images(4);
        PlaylistModel* m = make(PlaylistType::Image, files);
        QVERIFY(!m->isShuffle());
        for (int step = 1; step <= 8; ++step) {
            QVERIFY(m->advance(true));
            QCOMPARE(m->currentIndex(), step % 4);
        }
        QVERIFY(m->setCurrentIndex(3));
        QVERIFY(!m->advance(false)); // sequential still stops at the last item
        QCOMPARE(m->currentIndex(), 3);
    }

    void roundsHaveNoRepeats_data() {
        QTest::addColumn<int>("type");
        QTest::newRow("image") << int(PlaylistType::Image);
        QTest::newRow("video") << int(PlaylistType::Video);
        QTest::newRow("mixed") << int(PlaylistType::Mixed);
    }
    void roundsHaveNoRepeats() {
        QFETCH(int, type);
        QStringList files;
        for (int i = 0; i < 6; ++i) {
            const bool video = type == int(PlaylistType::Video) || (type == int(PlaylistType::Mixed) && i % 2);
            files << (video ? file(QStringLiteral("v%1.mp4").arg(i)) : image(QStringLiteral("m%1.png").arg(i)));
        }
        PlaylistModel* m = make(PlaylistType(type), files);
        QVERIFY(m_library->setShuffle(m->id(), true));
        for (int round = 0; round < 30; ++round) {
            const QString before = m->currentPath();
            if (round > 0) {
                QVERIFY(!m->advance(false)); // Loop off: a finished round stays finished
                QCOMPARE(m->currentPath(), before);
                QVERIFY(m->advance(true)); // next valid trigger: new round
                QVERIFY(m->currentPath() != before);
            }
            QStringList seen = playRound(m);
            // The item that opens a new round leaves the others (including the
            // previous round's last) to be played exactly once.
            QCOMPARE(seen.size(), files.size());
            seen.removeDuplicates();
            QCOMPARE(seen.size(), files.size());
        }
    }

    void loopOnNeverRepeatsBackToBack() {
        PlaylistModel* m = make(PlaylistType::Image, images(3));
        m_library->setShuffle(m->id(), true);
        for (int i = 0; i < 200; ++i) {
            const int before = m->currentIndex();
            QVERIFY(m->advance(true));
            QVERIFY(m->currentIndex() != before);
        }
    }

    void singleAndEmptyNeverReload() {
        PlaylistModel* empty = make(PlaylistType::Image, {});
        QVERIFY(m_library->setShuffle(empty->id(), true));
        QVERIFY(!empty->advance(true));
        QVERIFY(!empty->advance(false));
        QVERIFY(!m_library->setActive(empty->id(), 0, true));

        PlaylistModel* one = make(PlaylistType::Video, {file(QStringLiteral("only.mp4"))});
        QVERIFY(m_library->setActive(one->id()));
        QSignalSpy changed(one, &PlaylistModel::currentChanged);
        QVERIFY(m_library->setShuffle(one->id(), true));
        QVERIFY(!one->advance(true));  // MainWindow then restarts it when Loop video is on
        QVERIFY(!one->advance(false)); // ... and stops when it is off
        QCOMPARE(changed.count(), 0);
        QCOMPARE(one->currentIndex(), 0);
    }

    void skipsMissingInvalidAndUnsupported() {
        const QStringList files = images(5);
        PlaylistModel* m = make(PlaylistType::Image, files);
        QVERIFY(QFile::remove(files[1]));
        file(QStringLiteral("i2.png")); // now unreadable as an image
        m_library->database().insertItems(m->id(), {file(QStringLiteral("notes.txt"))}, QStringLiteral("image"), 5);
        m->reloadFromDatabase();
        QCOMPARE(m->count(), 6);
        m_library->setShuffle(m->id(), true);
        QSet<int> seen;
        for (int i = 0; i < 100; ++i) {
            QVERIFY(m->advance(true));
            seen.insert(m->currentIndex());
        }
        QCOMPARE(seen, (QSet<int>{0, 3, 4}));
        QVERIFY(QFile::remove(files[3]));
        QVERIFY(QFile::remove(files[4]));
        QVERIFY(m->setCurrentIndex(0));
        QVERIFY(!m->advance(true)); // nothing else eligible: current is kept
        QCOMPARE(m->currentIndex(), 0);
    }

    void staysInsideCategory() {
        PlaylistModel* m = make(PlaylistType::Image, images(6));
        const qint64 category = m_library->createFilter(m->id(), QStringLiteral("C"), FilterDefinition(),
                                                        QStringLiteral("selected"));
        const QSet<qint64> members{m->itemIdAt(1), m->itemIdAt(3), m->itemIdAt(5)};
        QVERIFY(m_library->setCategoryItems(category, m->id(), members));
        m_library->setShuffle(m->id(), true);
        QVERIFY(m_library->setActive(m->id(), category, true));
        for (int i = 0; i < 60; ++i) {
            QVERIFY(members.contains(m->itemIdAt(m->currentIndex())));
            QVERIFY(m->advance(true));
        }
    }

    void enablingOnActiveSelectsAtOnce() {
        PlaylistModel* m = make(PlaylistType::Image, images(4));
        QVERIFY(m_library->setActive(m->id()));
        QSignalSpy applied(m_library.get(), &PlaylistLibrary::activeCurrentChanged);
        QVERIFY(m_library->setShuffle(m->id(), true));
        QCOMPARE(applied.count(), 1);
        QVERIFY(m->currentIndex() != 0);
        QCOMPARE(playRound(m).size(), 3); // the item shown before counts as played
        QVERIFY(m_library->setShuffle(m->id(), false));
        QCOMPARE(applied.count(), 3); // two advances of the round; disabling changes nothing
    }

    void enablingOnInactiveWaitsForApply() {
        PlaylistModel* m = make(PlaylistType::Image, images(4));
        QSignalSpy changed(m, &PlaylistModel::currentChanged);
        QVERIFY(m_library->setShuffle(m->id(), true));
        QCOMPARE(changed.count(), 0);
        QVERIFY(m_library->setActive(m->id())); // "Use this playlist" resumes
        QCOMPARE(m->currentIndex(), 0);
        QVERIFY(m_library->setActive(0));
        QVERIFY(m_library->setActive(m->id(), 0, true)); // "Set as Wallpaper"
        QVERIFY(m->currentIndex() != 0);
    }

    void applyWithoutShuffleResumes() {
        PlaylistModel* m = make(PlaylistType::Image, images(4));
        QVERIFY(m->setCurrentIndex(2));
        QVERIFY(m_library->setActive(m->id(), 0, true));
        QCOMPARE(m->currentIndex(), 2);
    }

    void showNowAndRemoval() {
        PlaylistModel* m = make(PlaylistType::Image, images(4));
        m_library->setShuffle(m->id(), true);
        QVERIFY(m->advance(true));
        const QString first = m_media.filePath(QStringLiteral("i0.png"));
        const int chosen = m->currentIndex() == 3 ? 2 : 3;
        const QString shown = m->pathAt(chosen);
        QVERIFY(m->setCurrentIndex(chosen)); // Show now
        while (m->advance(false)) {
            QVERIFY(m->currentPath() != shown);
            QVERIFY(m->currentPath() != QDir::toNativeSeparators(first));
        }
        const QString removed = m->currentPath();
        QVERIFY(m->removeAt(m->currentIndex()));
        QVERIFY(m->isAvailable(m->currentIndex()));
        QVERIFY(m->currentPath() != removed);
    }

    void triggerStartsNewRound() {
        PlaylistModel* m = make(PlaylistType::Image, images(3));
        RotationSettings r;
        r.onUnlock = true;
        QVERIFY(m_library->setRotation(m->id(), r));
        QVERIFY(m_library->setActive(m->id()));
        m_library->setShuffle(m->id(), true);
        PlaylistRotation rotation(m_library.get(), nullptr);
        for (int i = 0; i < 20; ++i) {
            const int before = m->currentIndex();
            QVERIFY(rotation.fire(PlaylistRotation::Trigger::LockUnlock));
            QVERIFY(m->currentIndex() != before);
        }
    }

    void persistsPerPlaylistAndHistoryResets() {
        PlaylistModel* a = make(PlaylistType::Image, images(3));
        PlaylistModel* b = make(PlaylistType::Image, images(3));
        const qint64 aId = a->id(), bId = b->id();
        m_library->setShuffle(aId, true);
        playRound(a);
        QVERIFY(!a->advance(false));
        reopen();
        a = m_library->playlist(aId);
        QVERIFY(a->isShuffle());
        QVERIFY(!m_library->playlist(bId)->isShuffle());
        QCOMPARE(playRound(a).size(), 3); // a fresh round after restart
        QVERIFY(m_library->setShuffle(aId, false));
        reopen();
        QVERIFY(!m_library->playlist(aId)->isShuffle());
    }

    void deleteClearsAndImportCarries() {
        PlaylistModel* m = make(PlaylistType::Image, images(2));
        const qint64 id = m->id();
        m_library->setShuffle(id, true);
        const QString exported = m_media.filePath(QStringLiteral("export.mtv"));
        QVERIFY(m_library->exportLibrary(exported));
        QVERIFY(m_library->deletePlaylist(id));
        PlaylistModel* reused = make(PlaylistType::Image, images(2));
        QCOMPARE(reused->id(), id); // SQLite reuses the id...
        reopen();
        QVERIFY(!m_library->playlist(id)->isShuffle()); // ...without the setting
        QCOMPARE(m_library->importLibrary(exported), 1);
        const qint64 imported = m_library->listModel()->idAt(m_library->playlistCount() - 1);
        QVERIFY(imported != id);
        QVERIFY(m_library->playlist(imported)->isShuffle());
    }
};

QTEST_MAIN(PlaylistShuffleTests)
#include "PlaylistShuffleTests.moc"
