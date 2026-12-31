#pragma once

#include <QFuture>
#include <functional>

#include "ui/navigation/Route.h"
#include "core/async/Result.h"

#include <QColor>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <optional>

#include "core/catalog/CatalogModels.h"
#include "core/catalog/CatalogPaging.h"
#include "core/catalog/CatalogParser.h"
#include "core/catalog/CatalogPresentation.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/catalog/GenreTopSongs.h"
#include "ui/catalog/MoreByArtist.h"
#include "ui/catalog/MoreLikeThis.h"
#include "ui/catalog/SingleSongLookup.h"
#include "ui/tracks/TrackListModel.h"

namespace lmp::core {
class SavedAlbums;
class TrackActions;
namespace account {
class AccountLibraryEditor;
}
namespace catalog {
class CatalogService;
}
namespace addon {
class AddonHomeRows;
struct AddonHomeRow;
class AddonPages;
class PersonalRows;
}
namespace melometa {
class DailyListsSource;
class SimilarSongs;
class MelometaPages;
}
} // namespace lmp::core

namespace lmp::ui {

class ShareController;

class Navigator;

class TrackMenuController;

// The catalogue's album, playlist, chart and shelf pages (App.catalogPage;
// views/catalog.ts): a header, then the songs (or the cards of a list of
// albums, playlists or artists), with Play, Shuffle and Save to library on
// albums and playlists, and endless paging on charts and the long shelves.
//
// It follows the navigator: CatalogDetail routes of albums and playlists,
// SourceAlbum, ExternalPlaylist, Chart and Shelf routes load here (see
// catalog_routes for their parameters). A SourceAlbum route with
// "finding" = "1" first asks the service which album the song is on and then
// replaces itself with that album's route, so the pending page never stays
// in the history.
//
// GUI thread only.
class CatalogPageViewModel final : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.catalogPage")

    // "album", "playlist", "chart" or "shelf".
    Q_PROPERTY(QString kind READ kind NOTIFY changed FINAL)
    Q_PROPERTY(bool loading READ loading NOTIFY changed FINAL)
    // What the page will list, as far as its route tells: "song", "album",
    // "playlist" or "artist". Its placeholders look like that.
    Q_PROPERTY(QString expected READ expected NOTIFY changed FINAL)
    // Looking for a song's album.
    Q_PROPERTY(bool finding READ finding NOTIFY changed FINAL)
    Q_PROPERTY(QString error READ error NOTIFY changed FINAL)
    Q_PROPERTY(QString eyebrow READ eyebrow NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    // The page of one mood, genre or decade: "mood", "genre" or "decade", else empty; its
    // object among the browse tiles, and the colour the page has a hint of.
    Q_PROPERTY(QString tileKind READ tileKind NOTIFY changed FINAL)
    Q_PROPERTY(QString tileObject READ tileObject NOTIFY changed FINAL)
    Q_PROPERTY(QColor tileColour READ tileColour NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::GenreTopSongs* genreSongs READ genreSongs CONSTANT FINAL)
    Q_PROPERTY(QString byline READ byline NOTIFY changed FINAL)
    Q_PROPERTY(QString info READ info NOTIFY changed FINAL)
    Q_PROPERTY(QString description READ description NOTIFY changed FINAL)
    Q_PROPERTY(QUrl artworkUrl READ artworkUrl NOTIFY changed FINAL)
    Q_PROPERTY(QString artworkId READ artworkId NOTIFY changed FINAL)
    // Cards instead of songs (a list of albums, playlists or artists); while
    // loading, what is expected.
    Q_PROPERTY(bool showsCards READ showsCards NOTIFY changed FINAL)
    // The cards are all albums: in the List view they are release rows.
    Q_PROPERTY(bool releaseList READ releaseList NOTIFY changed FINAL)
    Q_PROPERTY(bool canSave READ canSave NOTIFY changed FINAL)
    // The songs on screen can be shared as a list.
    Q_PROPERTY(bool canShare READ canShare NOTIFY changed FINAL)
    Q_PROPERTY(bool saved READ saved NOTIFY changed FINAL)
    Q_PROPERTY(bool saving READ saving NOTIFY changed FINAL)
    // The kinds a page of uploads can show, and the one it shows; empty with
    // fewer than two.
    Q_PROPERTY(QStringList uploadKinds READ uploadKinds NOTIFY changed FINAL)
    Q_PROPERTY(int uploadKindIndex READ uploadKindIndex NOTIFY changed FINAL)
    // "idle", "loading", "failed" or "done".
    Q_PROPERTY(QString pagingState READ pagingState NOTIFY changed FINAL)
    // The songs that show: those that match findText, in the order of sorts[sort].
    Q_PROPERTY(lmp::ui::TrackListModel* tracks READ tracks CONSTANT FINAL)
    // Finding and sorting are offered once every song is here.
    Q_PROPERTY(bool canArrange READ canArrange NOTIFY changed FINAL)
    Q_PROPERTY(QString findText READ findText WRITE setFindText NOTIFY changed FINAL)
    Q_PROPERTY(QStringList sorts READ sorts NOTIFY changed FINAL)
    Q_PROPERTY(int sort READ sort WRITE setSort NOTIFY changed FINAL)
    Q_PROPERTY(lmp::ui::CatalogCardModel* cards READ cards CONSTANT FINAL)
    // The release rows (releaseCollection in the List view): the title, who
    // made it, the release date in the album column and the song count in
    // the time column. A row opens its release (openCard).
    Q_PROPERTY(lmp::ui::TrackListModel* releases READ releases CONSTANT FINAL)
    // An album's row of its artist's other albums; none in tests.
    Q_PROPERTY(lmp::ui::MoreByArtist* moreByArtist READ moreByArtist CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::MoreLikeThis* moreLikeThis READ moreLikeThis CONSTANT FINAL)

public:
    struct Parts {
        core::catalog::CatalogService& catalog;
        core::account::AccountLibraryEditor& editor;
        core::TrackActions& actions;
        TrackMenuController& trackMenu;
        Navigator& navigator;
        // Makes share links; none in tests.
        ShareController* share = nullptr;
        // Queues songs for download as one job (title, subtitle, picture).
        std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> download = {};
        // Addons mode: while `providerPages` says so, an album known by its
        // source identity comes from the addon that named it.
        std::function<bool()> providerPages = {};
        std::function<QFuture<core::Result<core::catalog::Detail>>(const core::account::LibraryArtistIdentity&,
                                                                    const QString& artist)>
            providerAlbum = {};
        // Lists the sections of the artists Melometa knows.
        core::melometa::MelometaPages* melometa = nullptr;
        // While `addonsInUse` says so: albums are saved on this PC, and Home's
        // shelves in full come from the day's lists.
        core::SavedAlbums* savedAlbums = nullptr;
        core::melometa::DailyListsSource* dailyLists = nullptr;
        core::melometa::SimilarSongs* similarSongs = nullptr;
        std::function<bool()> addonsInUse = {};
        // The lists of one country, from the account's server.
        core::melometa::DailyListsSource* servedWorld = nullptr;
        // Home's rows of the user's playback addons, in full.
        core::addon::AddonHomeRows* addonRows = nullptr;
        core::addon::PersonalRows* personalRows = nullptr;
        // Lists the sections of the artists an addon knows.
        core::addon::AddonPages* addonPages = nullptr;
        MoreByArtist* moreByArtist = nullptr;
        MoreLikeThis* moreLikeThis = nullptr;
    };

    // Everything in `parts` outlives this object.
    explicit CatalogPageViewModel(Parts parts, QObject* parent = nullptr);

    // A route this page shows.
    [[nodiscard]] static bool handles(const Route& route);

    [[nodiscard]] QString kind() const { return m_kind; }
    [[nodiscard]] bool loading() const { return m_loading; }
    [[nodiscard]] QString expected() const { return core::catalog::resourceTypeName(m_expected); }
    [[nodiscard]] bool finding() const { return m_finding; }
    [[nodiscard]] QString error() const { return m_error; }
    [[nodiscard]] QString eyebrow() const { return m_eyebrow; }
    [[nodiscard]] QString title() const { return m_title; }
    [[nodiscard]] QString tileKind() const { return m_tileKind; }
    [[nodiscard]] QString tileObject() const;
    [[nodiscard]] QColor tileColour() const;
    [[nodiscard]] GenreTopSongs* genreSongs() { return &m_genreSongs; }
    [[nodiscard]] QString byline() const { return m_byline; }
    [[nodiscard]] QString info() const;
    [[nodiscard]] QString description() const { return m_description; }
    [[nodiscard]] QUrl artworkUrl() const;
    [[nodiscard]] QString artworkId() const { return m_title; }
    [[nodiscard]] bool showsCards() const { return m_showsCards; }
    [[nodiscard]] bool releaseList() const { return m_showsCards && core::catalog::isReleaseList(m_cards.items()); }
    [[nodiscard]] bool canSave() const;
    [[nodiscard]] bool canShare() const;
    [[nodiscard]] bool saved() const;
    [[nodiscard]] bool saving() const { return m_saving; }
    [[nodiscard]] QStringList uploadKinds() const;
    [[nodiscard]] int uploadKindIndex() const;
    [[nodiscard]] QString pagingState() const;
    [[nodiscard]] TrackListModel* tracks() { return &m_tracks; }
    [[nodiscard]] bool canArrange() const;
    [[nodiscard]] QString findText() const { return m_findText; }
    void setFindText(const QString& text);
    [[nodiscard]] QStringList sorts() const;
    [[nodiscard]] int sort() const { return m_sort; }
    void setSort(int index);
    [[nodiscard]] CatalogCardModel* cards() { return &m_cards; }
    [[nodiscard]] TrackListModel* releases() { return &m_releases; }
    [[nodiscard]] MoreByArtist* moreByArtist() const { return m_moreByArtist; }
    [[nodiscard]] MoreLikeThis* moreLikeThis() const { return m_moreLikeThis; }

    Q_INVOKABLE void playRow(int row);
    Q_INVOKABLE void play();
    Q_INVOKABLE void shuffle();
    // The header's More menu: every song after the current one, or at the
    // end of the queue.
    Q_INVOKABLE void playNextAll();
    Q_INVOKABLE void addAllToQueue();
    Q_INVOKABLE void prepareSongMenu(int row);
    Q_INVOKABLE void openCard(int row);
    // Shows another of uploadKinds, in place: Back still leaves the page.
    Q_INVOKABLE void showUploadKind(int index);
    // A card's menu on an artist's Singles & EPs page: true when `row` is a
    // single whose one song is being looked up; cardSongLooked() follows,
    // with the song's menu prepared when there is one. False: open the
    // card's own menu now.
    Q_INVOKABLE bool lookUpCardSong(int row);
    Q_INVOKABLE void toggleSave();
    Q_INVOKABLE void share();
    // Downloads the songs on screen.
    Q_INVOKABLE void download();
    // The next page of a chart or a long shelf, when there is one.
    Q_INVOKABLE void loadMore();
    Q_INVOKABLE void retry();

    // A song's album: opens the finding page (Account mode songs).
    void openAlbumOf(const core::Track& track);
    // A song's album in Addons mode, by the identity the song names.
    void openProviderAlbumOf(const core::Track& track);

signals:
    void changed();
    // The album could not be saved or removed on this PC, and why.
    void saveFailed(const QString& message);
    // After lookUpCardSong(row): `song` is true when the song's menu is
    // prepared (TrackMenuController), false when the card's own menu should
    // open instead.
    void cardSongLooked(int row, bool song);

private:
    // Replaces the current page with `next`, while it is still the page the
    // latest request was made for.
    void replaceCurrent(const Route& next);
    void followNavigator();
    void load(const Route& route, bool force);
    // An empty page of `kind`, drawn for a list of `expected`.
    void reset(const QString& kind, core::catalog::ResourceType expected = core::catalog::ResourceType::Song);
    void showDetail(const core::catalog::Detail& detail, const QString& kind);
    // Whether Save keeps the album on this PC (else on the account).
    [[nodiscard]] bool savesHere() const;
    void toggleSaveHere();
    // Where the list a route names is; nothing when it is a shelf of the
    // account's Home.
    [[nodiscard]] core::melometa::DailyListsSource* listsFor(const Route& route) const;
    // One of the day's lists in full.
    void loadDailyList(core::melometa::DailyListsSource& lists, const Route& route);
    void showDailyList(const core::catalog::Shelf& shelf);
    void loadUploads(const QString& query, core::catalog::ResourceType type, bool force);
    // The uploads of `type`, or of the leading kind when it has none.
    void showUploads(core::catalog::ResourceType type);
    // `items` with the listener's likes on their songs.
    [[nodiscard]] QList<core::catalog::CatalogItem> withLikes(QList<core::catalog::CatalogItem> items) const;
    // A playback addon's Home row in full.
    void showAddonRow(const std::optional<core::addon::AddonHomeRow>& row);
    // What Play and Shuffle play.
    [[nodiscard]] const QList<core::Track>& playableSongs() const;
    // The playlists behind one of a playback addon's mood or genre tiles.
    void loadAddonMood(const QString& key);
    // The same of the account's server.
    void loadServedTile(const QString& tileId);
    // Opens `item`'s own page.
    void openRelease(const core::catalog::CatalogItem& item);
    void showItems(QList<core::catalog::CatalogItem> items);
    void fail(const QString& message);
    void startPager(QList<core::catalog::CatalogItem> items, std::optional<int> nextOffset, bool seed);
    void applyPagerItems();
    void setSongs(QList<core::Track> songs);
    // Shows m_songs as findText and the order in use say.
    void arrangeSongs();

    core::catalog::CatalogService& m_catalog;
    core::account::AccountLibraryEditor& m_editor;
    core::TrackActions& m_actions;
    TrackMenuController& m_trackMenu;
    Navigator& m_navigator;

    std::uint64_t m_request = 0;
    // The route the latest request was made for.
    Route m_requestRoute;
    QString m_kind;
    bool m_loading = false;
    core::catalog::ResourceType m_expected = core::catalog::ResourceType::Song;
    bool m_finding = false;
    QString m_error;
    QString m_eyebrow;
    // Whose or which place's list a page without a picture shows; before the
    // count in info().
    QString m_about;
    QString m_title;
    QString m_tileKind;
    QString m_byline;
    // A chart's subtitle, last on its info line (it has no byline).
    QString m_infoSuffix;
    QString m_description;
    QUrl m_artworkUrl;
    // The picture's own link, for a share link.
    QString m_shareArtwork;
    ShareController* m_share = nullptr;
    std::function<bool(const QString&, const QString&, const QString&, const QList<core::Track>&)> m_download;
    std::function<bool()> m_providerPages;
    std::function<QFuture<core::Result<core::catalog::Detail>>(const core::account::LibraryArtistIdentity&,
                                                                const QString& artist)>
        m_providerAlbum;
    core::melometa::MelometaPages* m_melometa = nullptr;
    core::SavedAlbums* m_savedAlbums = nullptr;
    core::melometa::DailyListsSource* m_dailyLists = nullptr;
    core::melometa::DailyListsSource* m_servedWorld = nullptr;
    core::melometa::SimilarSongs* m_similarSongs = nullptr;
    std::function<bool()> m_addonsInUse;
    core::addon::AddonHomeRows* m_addonRows = nullptr;
    core::addon::PersonalRows* m_personalRows = nullptr;
    core::addon::AddonPages* m_addonPages = nullptr;
    MoreByArtist* m_moreByArtist = nullptr;
    MoreLikeThis* m_moreLikeThis = nullptr;
    QString m_sourceUrl;
    bool m_showsCards = false;
    bool m_saving = false;
    // All of the page's songs, in its own order.
    QList<core::Track> m_songs;
    QString m_findText;
    int m_sort = 0;
    TrackListModel m_tracks;
    CatalogCardModel m_cards;
    SingleSongLookup m_singleSongs;
    GenreTopSongs m_genreSongs;
    TrackListModel m_releases;
    // A chart's or a long shelf's paging: which page loads next.
    std::optional<core::catalog::CatalogPager<core::catalog::CatalogItem>> m_pager;
    std::optional<core::catalog::ChartRef> m_chart;
    core::catalog::ResourceType m_shelfType = core::catalog::ResourceType::Unknown;
    QString m_shelfKey;
    // A service shelf whose See all pages from the service; empty otherwise.
    QString m_pagedShelfId;
    // A catalogue artist's section in full, which pages.
    QString m_artistId;
    std::optional<core::catalog::ArtistSection> m_artistSection;
    std::optional<core::catalog::Uploads> m_uploads;
    // The page is an artist's Singles & EPs in full.
    bool m_singlesShelf = false;
};

} // namespace lmp::ui
