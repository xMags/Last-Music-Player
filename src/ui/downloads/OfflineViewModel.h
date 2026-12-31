#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

#include "core/downloads/OfflineCollections.h"
#include "core/model/Track.h"
#include "ui/downloads/OfflineLibraryRead.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/menus/MenuItemListModel.h"
#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class DownloadManager;
class SettingsStore;
class TrackActions;
namespace db {
class DatabaseReader;
}
} // namespace lmp::core

namespace lmp::platform {
class IFolderPicker;
} // namespace lmp::platform

namespace lmp::ui {

class OfflineArtistPhotos;
class TrackMenuController;
class ToastQueue;

// Library's Downloads page and the download controls (`App.offline`; the
// reference's views/offline.ts): the songs downloaded on this PC with Play
// and Shuffle; the albums, artists and playlists cut down to what is
// downloaded, a card opening as a page of its own; the strip of downloads on
// their way (pause or resume all, cancel, retry) and the storage summary; the Download buttons of the player
// bar and collection headers; and the Settings "Downloads" card (the four
// rules and the folder).
//
// GUI thread only.
class OfflineViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.offline")

    Q_PROPERTY(QStringList tabs READ tabs CONSTANT FINAL)
    // The tabs' keys, in the order of `tabs`.
    Q_PROPERTY(QStringList tabKeys READ tabKeys CONSTANT FINAL)
    // "songs", "albums", "artists" or "playlists".
    Q_PROPERTY(QString tab READ tab WRITE setTab NOTIFY changed FINAL)
    // What the shown songs or cards are searched for.
    Q_PROPERTY(QString findText READ findText WRITE setFindText NOTIFY changed FINAL)
    // An album or artist opened from its card; empty for the tab's cards.
    Q_PROPERTY(QString groupTitle READ groupTitle NOTIFY changed FINAL)
    // An opened card's header: "DOWNLOADED ALBUM", "All albums", an album's
    // artist, and "12 songs · 48 min".
    Q_PROPERTY(QString groupEyebrow READ groupEyebrow NOTIFY changed FINAL)
    Q_PROPERTY(QString groupBackLabel READ groupBackLabel NOTIFY changed FINAL)
    Q_PROPERTY(QString groupByline READ groupByline NOTIFY changed FINAL)
    Q_PROPERTY(QString groupInfo READ groupInfo NOTIFY changed FINAL)
    Q_PROPERTY(QString groupArtworkUrl READ groupArtworkUrl NOTIFY changed FINAL)
    Q_PROPERTY(bool groupRound READ groupRound NOTIFY changed FINAL)
    // How many songs are downloaded, for "Remove all 12 songs from this PC".
    Q_PROPERTY(int downloadedCount READ downloadedCount NOTIFY changed FINAL)
    // A collection tab with nothing to show says why ("" otherwise).
    Q_PROPERTY(QString emptyTabText READ emptyTabText NOTIFY changed FINAL)
    Q_PROPERTY(bool showsCards READ showsCards NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* songs READ songs CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* cards READ cards CONSTANT FINAL)
    Q_PROPERTY(bool hasDownloads READ hasDownloads NOTIFY changed FINAL)
    // Settings' Downloaded songs row: "<n> songs on this PC · <size>", or how
    // to start; and whether anything is on the list at all (finished, queued,
    // running or failed), which shows Remove all downloads.
    Q_PROPERTY(QString storedSummary READ storedSummary NOTIFY changed FINAL)
    Q_PROPERTY(bool hasAnyDownloads READ hasAnyDownloads NOTIFY changed FINAL)
    // "42 songs · 312 MB", empty with nothing downloaded.
    Q_PROPERTY(QString summary READ summary NOTIFY changed FINAL)

    // The strip of downloads on their way.
    Q_PROPERTY(bool pendingShown READ pendingShown NOTIFY changed FINAL)
    Q_PROPERTY(QString pendingTitle READ pendingTitle NOTIFY changed FINAL)
    Q_PROPERTY(QString pendingDetail READ pendingDetail NOTIFY changed FINAL)
    Q_PROPERTY(int pendingPercent READ pendingPercent NOTIFY changed FINAL)
    Q_PROPERTY(bool pendingActive READ pendingActive NOTIFY changed FINAL)
    // How many songs of the batch failed, and how fast the rest come in
    // ("1.4 MB/s"; empty while paused or with nothing coming).
    Q_PROPERTY(int pendingFailed READ pendingFailed NOTIFY changed FINAL)
    Q_PROPERTY(QString pendingSpeed READ pendingSpeed NOTIFY changed FINAL)
    Q_PROPERTY(bool paused READ paused NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::MenuItemListModel* cardMenu READ cardMenu CONSTANT FINAL)
    // Songs still on their way (not failed), for the sidebar's count.
    Q_PROPERTY(int waitingCount READ waitingCount NOTIFY changed FINAL)
    // Goes up whenever a song's download mark changes (its state, percent
    // or error), so a binding that reads markOf() is read again.
    Q_PROPERTY(int markRevision READ markRevision NOTIFY marksChanged FINAL)
    // One map per job not finished: id, title, subtitle, state ("Queued",
    // "Paused", "Failed", "Downloading"), percent, failed, error.
    Q_PROPERTY(QVariantList pending READ pending NOTIFY changed FINAL)

    // Settings "Downloads".
    Q_PROPERTY(bool avoidMetered READ avoidMetered WRITE setAvoidMetered NOTIFY changed FINAL)
    Q_PROPERTY(bool autoLiked READ autoLiked WRITE setAutoLiked NOTIFY changed FINAL)
    Q_PROPERTY(bool onBattery READ onBattery WRITE setOnBattery NOTIFY changed FINAL)
    Q_PROPERTY(bool keepRecent READ keepRecent WRITE setKeepRecent NOTIFY changed FINAL)
    Q_PROPERTY(QString folder READ folder NOTIFY changed FINAL)

public:
    struct Parts {
        core::DownloadManager& downloads;
        core::TrackActions& actions;
        // Reads the library the collection tabs are cut down from, off the
        // GUI thread.
        core::db::DatabaseReader& reader;
        TrackMenuController& trackMenu;
        ToastQueue& toasts;
        platform::IFolderPicker& picker;
        // The song the player bar shows (another device's while it plays),
        // for the player bar's Download.
        std::function<std::optional<core::Track>()> currentTrack;
        // Whether songs can be downloaded now (Capabilities::downloadSongs).
        std::function<bool()> canDownload;
        // The key a remote song is downloaded under (downloadStableKey).
        std::function<QString(const core::Track&)> stableKey;
        // Keeps the tab between runs; may be missing.
        core::SettingsStore* settings = nullptr;
        // The Artists tab's photos, looked up by name; may be missing (the
        // cards then show a song's cover).
        OfflineArtistPhotos* artistPhotos = nullptr;
    };

    // Everything in `parts` outlives this object.
    explicit OfflineViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QStringList tabs() const;
    [[nodiscard]] QStringList tabKeys() const;
    [[nodiscard]] QString tab() const { return m_tab; }
    void setTab(const QString& tab);
    [[nodiscard]] QString findText() const { return m_findText; }
    void setFindText(const QString& text);
    [[nodiscard]] QString groupTitle() const;
    [[nodiscard]] QString groupEyebrow() const;
    [[nodiscard]] QString groupBackLabel() const;
    [[nodiscard]] QString groupByline() const;
    [[nodiscard]] QString groupInfo() const;
    [[nodiscard]] QString groupArtworkUrl() const;
    [[nodiscard]] bool groupRound() const;
    [[nodiscard]] int downloadedCount() const { return static_cast<int>(m_downloaded.size()); }
    [[nodiscard]] QString emptyTabText() const;
    [[nodiscard]] bool showsCards() const;
    [[nodiscard]] TrackListModel* songs() { return &m_songs; }
    [[nodiscard]] CollectionCardModel* cards() { return &m_cards; }
    [[nodiscard]] MenuItemListModel* cardMenu() { return &m_cardMenu; }
    [[nodiscard]] bool hasDownloads() const { return !m_downloaded.isEmpty(); }
    [[nodiscard]] QString storedSummary() const;
    [[nodiscard]] bool hasAnyDownloads() const;
    [[nodiscard]] QString summary() const;
    [[nodiscard]] bool pendingShown() const { return !m_pending.isEmpty(); }
    [[nodiscard]] QString pendingTitle() const { return m_pendingTitle; }
    [[nodiscard]] QString pendingDetail() const { return m_pendingDetail; }
    [[nodiscard]] int pendingPercent() const { return m_pendingPercent; }
    [[nodiscard]] bool pendingActive() const { return m_pendingActive; }
    [[nodiscard]] int pendingFailed() const { return m_pendingFailed; }
    [[nodiscard]] QString pendingSpeed() const { return m_pendingSpeed; }
    [[nodiscard]] bool paused() const;
    [[nodiscard]] int waitingCount() const { return m_waitingCount; }
    [[nodiscard]] int markRevision() const { return m_markRevision; }
    // A song's download mark (download-badge.ts downloadBadgeContent), by
    // its address: {state: "done" | "downloading" | "queued" | "failed" | "",
    // percent (-1 unknown), label}.
    Q_INVOKABLE QVariantMap markOf(const QString& remoteUrl) const;
    // The playing song's mark (the player bar's), in markOf's form. Found by
    // the song's download key, the matching the download service refuses a
    // song again by (as songDownloadState), so the bar never offers what the
    // service would refuse; by its address when the song has no key.
    // `address` is the bar's downloadAddress: it moves with the song, so a
    // binding that passes it is read again when the song changes.
    Q_INVOKABLE QVariantMap playingMark(const QString& address) const;
    // The song menu's download item for `track`: "" (songs cannot be kept
    // here, or this one is not from the service), "offer", "done",
    // "pending" or "failed".
    [[nodiscard]] QString songDownloadState(const core::Track& track) const;
    // Runs the song menu's "download", "remove-download" or
    // "retry-download"; a toast says when it starts or fails.
    void runSongDownload(const core::Track& track, const QString& action);
    // The same for all of a page's songs: "" when none of them can be kept here, "done" once
    // all that can be are, "pending" while the last of them are on their way, else "offer".
    // Bindings read markRevision with it.
    Q_INVOKABLE QString collectionDownloadState(const lmp::ui::TrackListModel* songs) const;
    // Takes back the downloads that are on their way; the finished songs stay.
    Q_INVOKABLE void stopCollectionDownload(const lmp::ui::TrackListModel* songs);
    Q_INVOKABLE void removeCollectionDownload(const lmp::ui::TrackListModel* songs);
    [[nodiscard]] QVariantList pending() const { return m_pending; }
    [[nodiscard]] bool avoidMetered() const;
    void setAvoidMetered(bool value);
    [[nodiscard]] bool autoLiked() const;
    void setAutoLiked(bool value);
    [[nodiscard]] bool onBattery() const;
    void setOnBattery(bool value);
    [[nodiscard]] bool keepRecent() const;
    void setKeepRecent(bool value);
    [[nodiscard]] QString folder() const;

    // Reads the library again (the page opening): playlists and recent
    // plays change without the downloads changing.
    Q_INVOKABLE void refresh();
    // A like changed somewhere, or the account's likes became known: every
    // heart is read again, in place.
    void refreshLiked();
    Q_INVOKABLE void openCard(int row);
    // Fills cardMenu for a card: it plays or queues the songs of it that are on this PC.
    Q_INVOKABLE bool prepareCardMenu(int row);
    Q_INVOKABLE void triggerCardMenu(const QString& itemId);
    Q_INVOKABLE void closeGroup();
    Q_INVOKABLE void play();
    Q_INVOKABLE void shuffle();
    Q_INVOKABLE void playRow(int row);
    // The heart on a song's row.
    Q_INVOKABLE void likeRow(int row);
    Q_INVOKABLE void prepareSongMenu(int row);
    Q_INVOKABLE void pauseAll();
    Q_INVOKABLE void resumeAll();
    // One song of the strip.
    Q_INVOKABLE void cancel(const QString& jobId, const QString& itemId);
    Q_INVOKABLE void retry(const QString& jobId, const QString& itemId);
    Q_INVOKABLE void retryAll();
    // The strip's close button: the songs still coming, or, with none, the
    // failed ones. Finished songs stay.
    Q_INVOKABLE void cancelAll();
    // Removes every download from this PC; a toast says so when that fails.
    Q_INVOKABLE void removeAll();
    Q_INVOKABLE void chooseFolder();
    // The player bar's Download: the song it shows.
    Q_INVOKABLE void downloadPlaying();
    // A collection's Download (its songs that can be downloaded).
    bool downloadTracks(const QString& title, const QString& subtitle, const QString& artworkUrl,
                        const QList<core::Track>& tracks);

    void setOwnerWindow(quintptr window) { m_ownerWindow = window; }

    // The downloaded songs as playable songs on this PC (for tests).
    [[nodiscard]] const QList<core::Track>& downloaded() const { return m_downloaded; }
    // The photos known for the downloaded songs' artists (picture
    // addresses), so they are kept on disk with the covers.
    [[nodiscard]] QStringList artistPhotoUrls() const;

signals:
    void changed();
    void marksChanged();

private:
    void reload();
    void showTab();
    // The downloaded songs with what the library knows about them (genre,
    // length, main artist), and the collection tabs' groups, made again only
    // when the set of downloaded songs changes (or `invalidate`: the library
    // or the account changed). The library is read on the reader; until its
    // answer comes the tabs keep what they show. A request while a read is
    // under way waits for it and then reads once more; `invalidate` also
    // drops that read's answer.
    void refreshGroups(bool invalidate);
    void startGroupsRead();
    void applyGroups(const OfflineLibraryRead& read);
    void markLiked();
    // The groups of the chosen tab, which the Songs tab doesn't have.
    [[nodiscard]] const QList<core::offline::OfflineGroup>* tabGroups() const;
    [[nodiscard]] const core::offline::OfflineGroup* groupOf(const QString& key) const;
    [[nodiscard]] const core::offline::OfflineGroup* openedGroup() const;

    core::DownloadManager& m_downloads;
    core::TrackActions& m_actions;
    core::db::DatabaseReader& m_reader;
    TrackMenuController& m_trackMenu;
    ToastQueue& m_toasts;
    platform::IFolderPicker& m_picker;
    std::function<std::optional<core::Track>()> m_currentTrack;
    std::function<bool()> m_canDownload;
    std::function<QString(const core::Track&)> m_stableKey;
    core::SettingsStore* m_settings = nullptr;
    OfflineArtistPhotos* m_artistPhotos = nullptr;
    quintptr m_ownerWindow = 0;
    QString m_tab = QStringLiteral("songs");
    QString m_findText;
    // The opened card's key on a collection tab; empty for the tab's cards.
    QString m_groupKey;
    QList<core::Track> m_downloaded;
    // m_downloadedKeys[i] is the download key of m_downloaded[i].
    QStringList m_downloadedKeys;
    // Whether each download is liked, by download key (markLiked).
    QHash<QString, bool> m_likedByKey;
    QString m_groupsSignature;
    // The newest groups read; an answer of an older one is dropped.
    std::uint64_t m_groupsGeneration = 0;
    bool m_groupsReading = false;
    bool m_groupsDirty = false;
    QList<core::Track> m_detailed;
    QList<core::offline::OfflineGroup> m_playlistGroups;
    QList<core::offline::OfflineGroup> m_albumGroups;
    QList<core::offline::OfflineGroup> m_artistGroups;
    std::uint64_t m_bytes = 0;
    TrackListModel m_songs;
    CollectionCardModel m_cards;
    MenuItemListModel m_cardMenu;
    QString m_menuGroupKey;
    QVariantList m_pending;
    QString m_pendingTitle;
    QString m_pendingDetail;
    int m_pendingPercent = 0;
    bool m_pendingActive = false;
    int m_waitingCount = 0;
    int m_markRevision = 0;
    struct Mark {
        QString state;
        int percent = -1;
        QString error;

        friend bool operator==(const Mark&, const Mark&) = default;
    };
    QHash<QString, Mark> m_marks;
    // The same marks by download key.
    QHash<QString, Mark> m_marksByKey;
    // Removes the songs whose download is at `state`; a toast says so when that fails.
    void removeSongsAt(QLatin1StringView state, const TrackListModel* songs);
    // A mark in markOf's form; no mark when `mark` is null.
    [[nodiscard]] static QVariantMap markMap(const Mark* mark);
    int m_pendingFailed = 0;
    QString m_pendingSpeed;
    std::uint64_t m_revision = 0;
};

} // namespace lmp::ui
