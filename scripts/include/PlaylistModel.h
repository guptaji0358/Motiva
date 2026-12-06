#pragma once

#include "LibraryDatabase.h"

#include <QAbstractListModel>
#include <QHash>
#include <QImage>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

// One playlist of the Motiva library (.mtv), as an ordered list model for
// PlaylistDialog's card view and for the playlist controller.
//
// Every change is written to the library database FIRST (in a transaction
// - see LibraryDatabase); the in-memory list only changes once the write
// succeeded, so what the UI shows is always what is on disk. On a failed
// write nothing changes and errorOccurred() carries the reason.
//
// Media files are only referenced, never moved/renamed/deleted. A file that
// disappears stays listed and flagged (AvailableRole) - advance() skips it,
// and nothing is silently removed from the database.
class PlaylistModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Roles {
        PathRole = Qt::UserRole + 1, // QString: native absolute path
        AvailableRole,               // bool: file currently exists
        IsCurrentRole,               // bool: row == currentIndex()
        ThumbnailRole,               // QImage: small preview (null until loaded, lazily)
        IsVideoRole,                 // bool
        ThumbnailPendingRole,        // bool: a preview is still being produced
    };

    struct AddResult {
        int added = 0;
        int duplicates = 0;  // already in this playlist (or repeated in the batch)
        int unsupported = 0; // missing, or not a supported file of this playlist's type
        bool failed = false; // database write failed - nothing was added
    };

    PlaylistModel(LibraryDatabase* db, const PlaylistInfo& info, QObject* parent = nullptr);

    // QAbstractListModel
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    qint64 id() const { return m_id; }
    QString name() const { return m_name; }
    PlaylistType type() const { return m_type; }
    bool isVideo() const { return m_type == PlaylistType::Video; }
    // A mixed playlist holds images and videos in one user-defined order;
    // each item's kind is its own (isVideoAt).
    bool isMixed() const { return m_type == PlaylistType::Mixed; }
    bool isVideoAt(int row) const;
    // Whether the item playback is on right now is a video (false: image or none).
    bool currentIsVideo() const { return m_current >= 0 && isVideoAt(m_current); }
    RotationSettings rotation() const { return m_rotation; }
    // Shuffle Mode: advance() picks a random eligible item instead of the next
    // one, without repeats until every eligible item has had its turn. Set
    // through PlaylistLibrary::setShuffle (which persists it); the history of
    // the running round is memory-only.
    bool isShuffle() const { return m_shuffle; }

    // Set by PlaylistLibrary: this playlist currently controls the wallpaper.
    bool isActive() const { return m_active; }

    // Playback scope (set by PlaylistLibrary while this playlist is active):
    // when scoped, advance()/ensureCurrentAvailable() only ever land on items
    // in the scope - a category's members - while the stored order, and every
    // item outside the scope, stay untouched. Unscoped = the whole playlist.
    bool isScoped() const { return m_scoped; }
    bool inScope(qint64 itemId) const { return !m_scoped || m_scope.contains(itemId); }
    QSet<qint64> scopeItemIds() const { return m_scope; }
    // Items playback rotates through (the whole playlist when unscoped).
    int scopeCount() const;
    // 1-based position of the current item among the scope's items in
    // playlist order; 0 if there is no current item or it is outside the scope.
    int scopePosition() const;

    int count() const { return m_items.size(); }
    QString pathAt(int row) const;
    bool isAvailable(int row) const;
    int availableCount() const;
    int currentIndex() const { return m_current; }
    QString currentPath() const { return pathAt(m_current); }
    qint64 mediaIdAt(int row) const;
    qint64 itemIdAt(int row) const;
    int rowOfItem(qint64 itemId) const;
    MediaFacts factsAt(int row) const;
    bool containsMedia(qint64 mediaId) const;

    // Re-reads this playlist's items from the library (after a media record
    // was relocated or merged). Order and current item come from the
    // database, so nothing about the playlist itself changes.
    void reloadFromDatabase();

    // Drops the in-memory preview thumbnails (Cleanup & Reset's "Delete
    // Cache"); cards re-request them lazily the next time they paint.
    // Returns how many cached previews were dropped.
    int clearThumbnailCache();

    // Whether `path` is a supported, existing file for this playlist's type.
    bool acceptsFile(const QString& path) const;
    static bool isImageFile(const QString& path);
    static bool isVideoFile(const QString& path); // backend video containers (not GIF)

    AddResult addFiles(const QStringList& paths, int insertRow = -1);
    bool removeAt(int row);
    bool clear();
    bool move(int from, int to); // QList::move semantics; current image stays current
    // Rewrites the whole sequence in one transaction. `itemIdsInOrder` must be
    // exactly this playlist's item ids (a permutation). The current item stays
    // current. This is the one order that wallpaper playback follows.
    bool setOrder(const QVector<qint64>& itemIdsInOrder);
    QVector<qint64> itemIds() const;
    bool setCurrentIndex(int row);
    // Next available item in order. wrap=false stops at the last item.
    // Returns false (current unchanged) if there is nowhere to go.
    // With shuffle on: a random item not yet played this round; wrap=false
    // stops when the round is complete, wrap=true starts a new one.
    bool advance(bool wrap = true);
    // Makes sure the current item is an available file, moving to the next
    // available one if not. False if no item is available.
    bool ensureCurrentAvailable();
    void refreshAvailability();

signals:
    void currentChanged();
    void contentsChanged(); // count, order, availability
    void errorOccurred(const QString& message);

private:
    friend class PlaylistLibrary;
    void setActive(bool active);
    // nullptr = whole playlist. Ids that are not items of this playlist are ignored.
    void setScope(const QSet<qint64>* itemIds);
    void setNameLocal(const QString& name) { m_name = name; }
    void setRotationLocal(const RotationSettings& r) { m_rotation = r; }
    void setShuffleLocal(bool on);
    // Starts a fresh round on a random item (a different one when another is
    // eligible). Used when a shuffled playlist is put on the desktop.
    bool startShuffleRound();

    struct Item {
        qint64 itemId = 0;
        qint64 mediaId = 0;
        QString path;
        QString key;
        bool available = true;
        MediaFacts facts;
    };

    void loadItems();

    bool persistCurrent();
    bool isUsable(int row) const; // available and inside the playback scope
    int nextAvailableAfter(int from, bool wrap);
    // A random eligible row other than `excludeRow`, or -1.
    int shuffledRow(int excludeRow, bool wrap);
    bool isShuffleEligible(int row);
    void moveCurrentTo(int row);
    void updateAvailability(int row);
    void emitRowChanged(int row);
    void requestThumbnail(const QString& key, const QString& path) const;
    void onThumbnailReady(const QString& key, const QImage& image);

    LibraryDatabase* m_db;
    qint64 m_id;
    QString m_name;
    PlaylistType m_type;
    RotationSettings m_rotation;
    bool m_active = false;
    bool m_scoped = false;
    QSet<qint64> m_scope;
    QVector<Item> m_items;
    int m_current = -1;
    bool m_shuffle = false;
    QSet<qint64> m_shufflePlayed; // item ids that were current in this round

    mutable QHash<QString, QImage> m_thumbnails;
    mutable QSet<QString> m_pendingThumbnails;
    QSet<QString> m_noThumbnail; // no preview obtainable - don't retry
};
