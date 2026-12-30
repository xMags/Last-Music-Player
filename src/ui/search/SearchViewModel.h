#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <functional>
#include <optional>

#include "core/catalog/CatalogParser.h"
#include "core/catalog/OnlineSearch.h"
#include "core/home/HomeModel.h"

#include <QFuture>
#include <QHash>

#include <optional>

#include "core/model/Track.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/library/CollectionCardModel.h"
#include "ui/search/SearchSource.h"
#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class PlayerController;
class SettingsStore;
class TrackActions;
} // namespace lmp::core

namespace lmp::core::db {
class GroupQueries;
} // namespace lmp::core::db

namespace lmp::core::catalog {
class BroadcastSource;
class CatalogService;
}


namespace lmp::ui {

class Navigator;
class TrackMenuController;
struct CoverSource;

// Browse and search (`App.search`; views/search.ts with the current app's
// recent searches). With no query: the recent searches and the category
// tiles (the library's genres, then built-in shortcuts). Typing searches
// after 350 ms; Enter searches at once. A query that stays the same for two
// seconds, or is searched with Enter, joins the recent searches (legacy
// RecentSearches setting, six at most).
//
// Results as the reference groups them (BrowseGroupingPolicy): the top
// result and the first four songs side by side, then artists, albums and
// playlists as card rows, then every song with List / Grid and a sort.
//
// Every search carries a generation number; an answer for an older one is
// dropped, so a slow answer never replaces a newer one.
//
// GUI thread only.
class SearchViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.search")

    Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged FINAL)
    // "landing", "searching" (no answer yet), "results" or "empty".
    Q_PROPERTY(QString state READ state NOTIFY stateChanged FINAL)
    // Why the last search failed ("error" state); empty otherwise.
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged FINAL)
    Q_PROPERTY(QStringList recentSearches READ recentSearches NOTIFY recentSearchesChanged FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* categories READ categories CONSTANT FINAL)
    // The top result: "song", "artist", "album" or "" (none).
    Q_PROPERTY(QString topKind READ topKind NOTIFY resultsChanged FINAL)
    // The library's key of an artist or album that is the top result.
    Q_PROPERTY(QString topKey READ topKey NOTIFY resultsChanged FINAL)
    // Still being asked for: the top result, and more songs. The page keeps
    // their places, so that nothing moves when they come.
    Q_PROPERTY(bool topPending READ topPending NOTIFY resultsChanged FINAL)
    Q_PROPERTY(bool songsPending READ songsPending NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QString topTitle READ topTitle NOTIFY resultsChanged FINAL)
    // What the top result is ("Song", "Artist", "Album", "Single", ...) and
    // who made it ("Pritam"); the card joins them into one line.
    Q_PROPERTY(QString topPill READ topPill NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QString topDetail READ topDetail NOTIFY resultsChanged FINAL)
    // A song top result's like button.
    Q_PROPERTY(bool topLiked READ topLiked NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QUrl topArtworkUrl READ topArtworkUrl NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QString topArtworkId READ topArtworkId NOTIFY resultsChanged FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* topSongs READ topSongs CONSTANT FINAL)
    // How many of them there are at most.
    Q_PROPERTY(int topSongCount MEMBER TopSongCount CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* songs READ songs CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* artists READ artists CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* albums READ albums CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* playlists READ playlists CONSTANT FINAL)
    // The first remixes and uploads, of the kind that says most.
    Q_PROPERTY(lmp::ui::CatalogCardModel* uploads READ uploads CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::CollectionCardModel* podcasts READ podcasts CONSTANT FINAL)
    // Music videos, and live radio stations by that name.
    Q_PROPERTY(lmp::ui::TrackListModel* videos READ videos CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::TrackListModel* stations READ stations CONSTANT FINAL)
    // "loading" while no artist is shown and they are still asked for, else empty.
    Q_PROPERTY(QString artistsState READ artistsState NOTIFY resultsChanged FINAL)
    // While no album is shown: "loading" while the album service is asked,
    // "failed" when it did not answer (retryAlbums() asks again), else empty.
    Q_PROPERTY(QString albumsState READ albumsState NOTIFY resultsChanged FINAL)
    // All songs' sort: an index into songSorts (Relevance, Title, Artist, Duration).
    Q_PROPERTY(int songSort READ songSort WRITE setSongSort NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QStringList songSorts READ songSorts CONSTANT FINAL)

public:
    struct Parts {
        SearchSource& source;
        core::db::GroupQueries& groups;
        core::TrackActions& actions;
        core::PlayerController& player;
        core::SettingsStore& settings;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // The account library in Account mode, else nothing: Browse's tiles
        // then come from it as the reference client ranks them.
        std::function<std::optional<core::home::HomeLibrary>()> accountLibrary = {};
        // The catalogue's search, used while `online` says so (Account mode):
        // the songs and cards the service finds, a pasted link included.
        core::catalog::CatalogService* catalog = nullptr;
        std::function<bool()> online = {};
        // The code of a pasted share link, which opens its item instead of
        // a search.
        std::function<std::optional<QString>(const QString&)> shareCode = {};
        // Songs an account server without a catalogue finds, joined after the
        // local results once they come; nothing elsewhere. A failure keeps
        // the local results as they are.
        std::function<QFuture<core::Result<QList<core::Track>>>(const QString&)> remoteSongs = {};
        // The addons' search, used while `addonsInUse` says so: the library's
        // songs first, then what the addons find, as they find it.
        core::catalog::OnlineSearch* addonSearch = nullptr;
        std::function<bool()> addonsInUse = {};
        // Asked for live radio beside the search above, used while
        // `stationsApart` says that search finds none.
        core::catalog::BroadcastSource* broadcasts = nullptr;
        std::function<bool()> stationsApart = {};
    };

    // The pause after typing (views/search.ts and the current app: 350 ms)
    // and how long a query must stay before it joins the recent searches.
    static constexpr int TypingDelayMs = 350;
    static constexpr int RecentDwellMs = 2000;
    // How long the last results stay while a new search has found nothing yet.
    static constexpr int PatienceMs = 1500;
    static constexpr int TopSongCount = 4;
    static constexpr int CategoryTileCount = 8;
    // As many videos, and as many stations, as a section shows.
    static constexpr int ExtrasShown = 6;
    static constexpr int UploadsShown = 10;

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit SearchViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] QString query() const { return m_query; }
    void setQuery(const QString& query);
    [[nodiscard]] QString state() const { return m_state; }
    [[nodiscard]] QString errorText() const { return m_errorText; }
    [[nodiscard]] QStringList recentSearches() const { return m_recent; }
    [[nodiscard]] CollectionCardModel* categories() { return &m_categories; }
    [[nodiscard]] QString topKind() const { return m_topKind; }
    [[nodiscard]] QString topKey() const { return m_topKey; }
    [[nodiscard]] bool topPending() const { return m_topPending; }
    [[nodiscard]] bool songsPending() const { return m_songsPending; }
    [[nodiscard]] QString topTitle() const { return m_topTitle; }
    [[nodiscard]] QString topPill() const { return m_topPill; }
    [[nodiscard]] QString topDetail() const { return m_topDetail; }
    [[nodiscard]] bool topLiked() const { return m_topSong && m_topSong->liked; }
    [[nodiscard]] QUrl topArtworkUrl() const { return m_topArtworkUrl; }
    [[nodiscard]] QString topArtworkId() const { return m_topArtworkId; }
    [[nodiscard]] TrackListModel* topSongs() { return &m_topSongs; }
    [[nodiscard]] TrackListModel* songs() { return &m_songs; }
    [[nodiscard]] CollectionCardModel* artists() { return &m_artists; }
    [[nodiscard]] CollectionCardModel* albums() { return &m_albums; }
    [[nodiscard]] CollectionCardModel* playlists() { return &m_playlists; }
    [[nodiscard]] CollectionCardModel* podcasts() { return &m_podcasts; }
    [[nodiscard]] CatalogCardModel* uploads() { return &m_uploads; }
    [[nodiscard]] TrackListModel* videos() { return &m_videos; }
    [[nodiscard]] TrackListModel* stations() { return &m_stations; }
    [[nodiscard]] QString artistsState() const { return m_artistsState; }
    [[nodiscard]] QString albumsState() const { return m_albumsState; }
    Q_INVOKABLE void retryAlbums();
    [[nodiscard]] int songSort() const { return m_songSort; }
    void setSongSort(int sort);
    [[nodiscard]] QStringList songSorts() const;
    // The generation of the latest search (for tests).
    [[nodiscard]] quint64 generation() const { return m_generation; }

    // Enter: search now, and remember the query.
    Q_INVOKABLE void searchNow();
    // Ctrl+K: the page puts the caret in its search field.
    // Puts the caret in Browse's search field: with the text selected (Ctrl+K),
    // or after it (`atEnd`, typing handed over from Home's box).
    Q_INVOKABLE void requestFocus(bool atEnd = false) { emit focusRequested(atEnd); }
    Q_INVOKABLE void useRecent(int row);
    Q_INVOKABLE void removeRecent(int row);
    Q_INVOKABLE void clearRecents();
    // Reads the category tiles again (the page opens).
    Q_INVOKABLE void refreshLanding();
    // The music source changed: the landing, and the results shown, are made
    // again from the new source (the search is not recorded again).
    void reloadForSource();
    // A category tile: a genre of the library opens its page; a shortcut searches.
    Q_INVOKABLE void openCategory(int row);
    Q_INVOKABLE void openTop();
    // Likes or unlikes a song top result.
    Q_INVOKABLE void likeTop();
    // A card of "artists", "albums", "playlists" or "podcasts".
    Q_INVOKABLE void openCard(const QString& group, int row);
    // The one card at `row` of such a group for a card menu, when it was found online; null
    // for one of the library's. The next call replaces it.
    Q_INVOKABLE lmp::ui::CatalogCardModel* onlineCard(const QString& group, int row);
    // The same for the top result.
    Q_INVOKABLE lmp::ui::CatalogCardModel* onlineTopCard();
    // False when the top result is not a song.
    Q_INVOKABLE bool prepareTopSongMenu();
    // Plays a song of `uploads`, or opens the page of anything else.
    Q_INVOKABLE void openUpload(int row);
    Q_INVOKABLE void openAllUploads();
    // A song of "top" (the first four) or "all", or one of "videos" or "stations".
    Q_INVOKABLE void playSong(const QString& list, int row);
    Q_INVOKABLE void likeSong(const QString& list, int row);
    Q_INVOKABLE void prepareSongMenu(const QString& list, int row);

signals:
    void queryChanged();
    void stateChanged();
    void recentSearchesChanged();
    void resultsChanged();
    void focusRequested(bool atEnd);

private:
    [[nodiscard]] CollectionCardModel* cardsNamed(const QString& group);
    // What was found online at `row` of `group`; null for a card of the library's.
    [[nodiscard]] const core::catalog::CatalogItem* onlineItem(const QString& group, int row);
    // What the addons found so far, and what the library has.
    struct AddonAnswer {
        QString query;
        SearchHits local;
        core::catalog::OnlineResults results;
    };

    void refreshAccountLanding(const core::home::HomeLibrary& library);
    void startSearch(quint64 generation, const QString& query);
    void searchStations(quint64 generation, const QString& query);
    void showStations(const QList<core::Track>& stations);
    void searchPodcasts(quint64 generation, const QString& query);
    void showPodcasts(const QList<core::catalog::CatalogItem>& podcasts);
    // The search running now has its answer on screen.
    [[nodiscard]] bool isAnswered() const;
    // A page of placeholders: nothing of this search is known yet.
    void showWaiting();
    void applyOnline(quint64 generation, const QString& query, const core::catalog::SearchAll& found);
    void noteShown(const QString& query);
    // The lists; `ownPlaylists` come before the ones found.
    void showFound(const core::catalog::SearchAll& found, const QList<CollectionCardModel::Card>& ownPlaylists = {});
    void showTop(const core::catalog::SearchAll& found);
    void showTopSong(const core::Track& song, const CoverSource& cover);
    void clearTop();
    void clearPending();
    void searchAddons(quint64 generation, const QString& query);
    void takeAddonAnswer(const AddonAnswer& answer);
    void endPatience();
    void applyAddons(const AddonAnswer& answer);
    void showAddonState(const core::catalog::OnlineResults& results);
    [[nodiscard]] bool hasResults() const;
    // The videos, podcasts, stations and uploads, which few sources find.
    void showExtras(const core::catalog::SearchAll& found);
    // Local hits first, then the server's songs they do not already hold.
    void joinRemote(quint64 generation, const QString& query, const SearchHits& local);
    void run();
    void apply(quint64 generation, const QString& query, SearchHits hits);
    void showSongs();
    void setState(const QString& state);
    void record(const QString& query);
    void followPlayer();
    [[nodiscard]] TrackListModel* listNamed(const QString& list);

    SearchSource& m_source;
    core::db::GroupQueries& m_groups;
    core::TrackActions& m_actions;
    core::PlayerController& m_player;
    core::SettingsStore& m_settings;
    TrackMenuController& m_trackMenu;
    Navigator& m_navigator;

    QTimer m_typing;
    QTimer m_dwell;
    // Runs while the last results stay for a new search of the addons.
    QTimer m_patience;
    std::optional<AddonAnswer> m_heldAnswer;
    QString m_query;
    QString m_state = QStringLiteral("landing");
    QString m_errorText;
    quint64 m_generation = 0;
    // The search that was answered last, and the one the top result is of.
    quint64 m_answeredGeneration = 0;
    quint64 m_topGeneration = 0;
    QString m_shownQuery;
    QStringList m_recent;
    CollectionCardModel m_categories;
    std::function<std::optional<core::home::HomeLibrary>()> m_accountLibrary;
    core::catalog::CatalogService* m_catalog = nullptr;
    std::function<bool()> m_online;
    std::function<std::optional<QString>(const QString&)> m_shareCode;
    std::function<QFuture<core::Result<QList<core::Track>>>(const QString&)> m_remoteSongs;
    core::catalog::OnlineSearch* m_addonSearch = nullptr;
    std::function<bool()> m_addonsInUse;
    core::catalog::BroadcastSource* m_broadcasts = nullptr;
    std::function<bool()> m_stationsApart;
    // What m_broadcasts found for this search, which may come first or last.
    QList<core::Track> m_stationsFound;
    QString m_artistsState;
    QString m_albumsState;
    bool m_topPending = false;
    bool m_songsPending = false;
    // The cards of an online search, by group, and its top card.
    QHash<QString, QList<core::catalog::CatalogItem>> m_onlineCards;
    std::optional<core::catalog::CatalogItem> m_onlineTop;
    QList<core::catalog::CatalogItem> m_onlinePodcasts;
    // The same of podcasts, from a service whose search has none.
    QList<core::catalog::CatalogItem> m_podcastsFound;
    QList<core::Track> m_hits;
    QString m_topKind;
    QString m_topTitle;
    QString m_topPill;
    QString m_topDetail;
    QUrl m_topArtworkUrl;
    QString m_topArtworkId;
    std::optional<core::Track> m_topSong;
    QString m_topKey;
    // The card whose menu was asked for last.
    // Owned here, not by the page it is handed to.
    CatalogCardModel m_menuCard{this};
    TrackListModel m_topSongs;
    TrackListModel m_songs;
    CollectionCardModel m_artists;
    CollectionCardModel m_albums;
    CollectionCardModel m_playlists;
    CollectionCardModel m_podcasts;
    CatalogCardModel m_uploads;
    TrackListModel m_videos;
    TrackListModel m_stations;
    int m_songSort = 0;
};

} // namespace lmp::ui
