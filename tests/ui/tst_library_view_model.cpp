#include <QDateTime>
#include <QFile>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>

#include <memory>

#include "../core/FakeTagReader.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/db/CollectionRepository.h"
#include "core/db/FoundDetailsRepository.h"
#include "core/db/FollowedArtistRepository.h"
#include "core/db/GroupQueries.h"
#include "core/library/ArtistFollowService.h"
#include "core/db/LibraryQueries.h"
#include "core/library/ArtworkCache.h"
#include "core/library/LibraryScanner.h"
#include "core/library/CollectionActions.h"
#include "core/library/HomeMixService.h"
#include "core/library/MissingDetailsFinder.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/model/CatalogSourceKey.h"
#include "core/settings/SettingKeys.h"
#include "ui/library/LibraryCards.h"
#include "ui/library/LibraryViewModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/player/PlayerBarViewModel.h"
#include "ui/player/QueueRailViewModel.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::Track;
using lmp::ui::CollectionCardModel;
using lmp::ui::LibraryViewModel;
using lmp::ui::Navigator;
using lmp::ui::Route;

// The Library page's tabs read the local library: system playlists, groups,
// History and Songs; the tab is kept per history entry and cards open pages.
class LibraryViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void emptyLibraryShowsOnlyFavourites();
    void anAccountLibraryIsNeverEmpty();
    void tabsReadTheLibrary();
    void tabIsKeptInTheHistoryEntry();
    void choicesAreKeptBetweenRuns();
    void cardsOpenCollectionPages();
    void songsSortAndFilter();
    void aNewSongKeepsTheSongsPagesPlace();
    void downloadsAreToldFromOwnFiles();
    void anAccountsSongsAreListedToo();
    void albumsSortAndAreFound();
    void favouriteArtistsAreMarked();
    void recentlyAddedGroupsTheNewestAlbums();
    void seeAllMixesShowsOnlyMixes();
    void likingUpdatesFavourites();
    void songMenuGoesToAlbum();
    void aFoundCoverReachesTheLibraryAndThePlayer();

private:
    void addSong(const QString& title, const QString& artist, const QString& album, const QString& genre,
                 double seconds = 200.0);
    [[nodiscard]] Track storedSong(const QString& title) const;
    [[nodiscard]] static QStringList titles(const CollectionCardModel& cards);

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_queries;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::core::CollectionActions> m_collectionActions;
    std::unique_ptr<lmp::core::HomeMixService> m_mixes;
    std::unique_ptr<lmp::test::FakeTagReader> m_tags;
    std::unique_ptr<QTemporaryDir> m_thumbs;
    std::unique_ptr<lmp::core::ArtworkCache> m_artwork;
    std::unique_ptr<lmp::core::LibraryScanner> m_scanner;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<Navigator> m_navigator;
    std::unique_ptr<LibraryViewModel> m_model;
    QMap<QString, Track> m_songs;
};

void LibraryViewModelTest::init()
{
    m_player = std::make_unique<PlayerFixture>();
    QVERIFY(m_player->ok());
    m_modes = std::make_unique<lmp::test::ModeServiceFixture>();
    m_modes->modes.start();
    m_controller = m_player->makeController();
    lmp::core::db::Database& database = m_player->library.database();
    m_queries = std::make_unique<lmp::core::db::LibraryQueries>(database);
    m_collections = std::make_unique<lmp::core::db::CollectionRepository>(database);
    m_groups = std::make_unique<lmp::core::db::GroupQueries>(database);
    m_gate = std::make_unique<lmp::core::UserDataOperationGate>();
    m_actions = std::make_unique<lmp::core::TrackActions>(lmp::core::TrackActions::Dependencies{
        *m_controller, m_player->tracks, *m_collections, *m_groups, m_modes->modes, *m_gate});
    m_collectionActions = std::make_unique<lmp::core::CollectionActions>(*m_collections, *m_gate);
    m_mixes = std::make_unique<lmp::core::HomeMixService>(*m_queries, *m_groups, [] { return QDate(2026, 11, 23); });
    m_tags = std::make_unique<lmp::test::FakeTagReader>();
    m_thumbs = std::make_unique<QTemporaryDir>();
    m_artwork = std::make_unique<lmp::core::ArtworkCache>(m_thumbs->path(), nullptr);
    m_scanner = std::make_unique<lmp::core::LibraryScanner>(lmp::core::LibraryScanner::Dependencies{
        *m_tags, *m_artwork, m_player->tracks, *m_queries, m_player->settings, *m_gate});
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_navigator = std::make_unique<Navigator>();
    m_model = std::make_unique<LibraryViewModel>(LibraryViewModel::Parts{
        *m_queries, *m_groups, *m_actions, *m_collectionActions, *m_mixes, *m_controller, *m_scanner, *m_menu, *m_navigator});
    m_songs.clear();
}

void LibraryViewModelTest::cleanup()
{
    m_model.reset();
    m_navigator.reset();
    m_menu.reset();
    m_scanner.reset();
    m_artwork.reset();
    m_thumbs.reset();
    m_tags.reset();
    m_mixes.reset();
    m_collectionActions.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_queries.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

void LibraryViewModelTest::addSong(const QString& title, const QString& artist, const QString& album,
                                   const QString& genre, double seconds)
{
    Track track = m_player->song(title);
    track.artist = artist;
    track.album = album;
    track.genre = genre;
    track.durationSeconds = seconds;
    QVERIFY(m_player->tracks.upsertLocalTrack(track, lmp::core::catalogSourceKey(track)).isOk());
    m_songs.insert(title, track);
}

Track LibraryViewModelTest::storedSong(const QString& title) const
{
    return m_songs.value(title);
}

QStringList LibraryViewModelTest::titles(const CollectionCardModel& cards)
{
    QStringList list;
    for (int row = 0; row < cards.count(); ++row) {
        list.append(cards.cardAt(row).title);
    }
    return list;
}

void LibraryViewModelTest::emptyLibraryShowsOnlyFavourites()
{
    m_model->refresh();
    QVERIFY(m_model->empty());
    // Most Played and New Songs are left out while they have nothing.
    QCOMPARE(titles(*m_model->playlists()), QStringList{QStringLiteral("Liked Songs")});
    QCOMPARE(m_model->albums()->count(), 0);
    QCOMPARE(m_model->songs()->totalCount(), 0);
}

void LibraryViewModelTest::anAccountLibraryIsNeverEmpty()
{
    // "Choose music folder" says nothing about an account's library.
    LibraryViewModel model(LibraryViewModel::Parts{.library = *m_queries,
                                                   .groups = *m_groups,
                                                   .actions = *m_actions,
                                                   .collections = *m_collectionActions,
                                                   .mixes = *m_mixes,
                                                   .player = *m_controller,
                                                   .scanner = *m_scanner,
                                                   .trackMenu = *m_menu,
                                                   .navigator = *m_navigator,
                                                   .mode = &m_modes->modes});
    model.refresh();
    QVERIFY(model.empty());
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Account));
    model.refresh();
    QVERIFY(!model.empty());
}

void LibraryViewModelTest::tabsReadTheLibrary()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    addSong(QStringLiteral("Two"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    addSong(QStringLiteral("Three"), QStringLiteral("Canyon"), QStringLiteral("Valleys"), QStringLiteral("Ambient"));
    QSignalSpy content(m_model.get(), &LibraryViewModel::contentChanged);
    m_model->refresh();
    QCOMPARE(content.count(), 1);
    QVERIFY(!m_model->empty());

    // "Your playlists": the system playlists with songs (and the user's own).
    const QStringList playlists = titles(*m_model->playlists());
    QCOMPARE(playlists, (QStringList{QStringLiteral("Liked Songs"), QStringLiteral("New Songs")}));
    QCOMPARE(m_model->playlists()->cardAt(1).subtitle, QStringLiteral("3 songs"));
    QCOMPARE(m_model->playlists()->cardAt(0).kind, QStringLiteral("system"));
    QCOMPARE(m_model->playlists()->cardAt(0).key, QStringLiteral("smart-liked"));
    QCOMPARE(m_model->playlists()->cardAt(0).artworkUrl, QUrl(QStringLiteral("image://placeholder/mixes/liked-songs")));

    // Today's mixes, each marked as one.
    QCOMPARE(m_model->mixes()->count(), 9);
    QCOMPARE(m_model->mixes()->cardAt(0).kind, QStringLiteral("mix"));
    // Named after its genre, as on Home.
    QCOMPARE(m_model->mixes()->cardAt(0).title, QStringLiteral("Rock"));
    QCOMPARE(m_model->mixes()->cardAt(0).label, QStringLiteral("Daily mix"));
    // On silk of its own, as on Home, instead of a picture.
    QCOMPARE(m_model->mixes()->cardAt(0).artworkUrl, QUrl());
    QCOMPARE(m_model->mixes()->cardAt(0).silk, lmp::ui::SilkLook::forCover(QStringLiteral("daily-1")));

    // Every collection card has the collection menu; its items play the
    // card's songs (Download and Share join where they exist).
    m_model->prepareCollectionMenu(QStringLiteral("system"), QStringLiteral("smart-recent"), QStringLiteral("New Songs"));
    QCOMPARE(m_model->cardMenu()->count(), 4);
    QCOMPARE(m_model->cardMenu()->idAt(0), QStringLiteral("play"));
    QCOMPARE(m_model->cardMenu()->idAt(3), QStringLiteral("shuffle"));
    // An account artist's menu: the saved songs, then Follow and View artist.
    QVERIFY(m_model->prepareArtistMenu(QStringLiteral("Night Owls"), true));
    QCOMPARE(m_model->cardMenu()->idAt(0), QStringLiteral("play"));
    QVERIFY(m_model->cardMenu()->index(0).data(lmp::ui::MenuItemListModel::EnabledRole).toBool());
    const int follow = m_model->cardMenu()->count() - 2;
    QCOMPARE(m_model->cardMenu()->idAt(follow), QStringLiteral("follow"));
    QVERIFY(m_model->cardMenu()->index(follow).data(lmp::ui::MenuItemListModel::DangerRole).toBool());
    QCOMPARE(m_model->cardMenu()->idAt(follow + 1), QStringLiteral("details"));
    QVERIFY(m_model->prepareArtistMenu(QStringLiteral("Nobody Here"), false));
    QVERIFY(!m_model->cardMenu()->index(0).data(lmp::ui::MenuItemListModel::EnabledRole).toBool());
    QVERIFY(!m_model->prepareArtistMenu(QStringLiteral("  "), false));

    QStringList albums = titles(*m_model->albums());
    albums.sort();
    QCOMPARE(albums, (QStringList{QStringLiteral("Late Hours"), QStringLiteral("Valleys")}));
    QStringList artists = titles(*m_model->artists());
    artists.sort();
    QCOMPARE(artists, (QStringList{QStringLiteral("Canyon"), QStringLiteral("Night Owls")}));
    QCOMPARE(m_model->artists()->cardAt(0).kind, QStringLiteral("artist"));
    QCOMPARE(m_model->songs()->totalCount(), 3);
}

void LibraryViewModelTest::tabIsKeptInTheHistoryEntry()
{
    m_navigator->push(Route(Route::Kind::Library));
    QCOMPARE(m_model->tab(), QStringLiteral("recent"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("tab")), QStringLiteral("recent"));
    QSignalSpy tab(m_model.get(), &LibraryViewModel::tabChanged);
    m_model->setTab(QStringLiteral("albums"));
    QCOMPARE(tab.count(), 1);
    m_model->setTab(QStringLiteral("nonsense"));
    QCOMPARE(m_model->tab(), QStringLiteral("albums"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("tab")), QStringLiteral("albums"));

    // A fresh Library entry starts on Recently added; Back returns to Albums.
    m_navigator->push(Route(Route::Kind::Settings));
    m_navigator->push(Route(Route::Kind::Library));
    QCOMPARE(m_model->tab(), QStringLiteral("recent"));
    m_navigator->back();
    m_navigator->back();
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Library);
    QCOMPARE(m_model->tab(), QStringLiteral("albums"));
}

void LibraryViewModelTest::choicesAreKeptBetweenRuns()
{
    // Only one library follows the pages at a time, as in the app.
    m_model.reset();
    const auto make = [this]() {
        return std::make_unique<LibraryViewModel>(LibraryViewModel::Parts{.library = *m_queries,
                                                                           .groups = *m_groups,
                                                                           .actions = *m_actions,
                                                                           .collections = *m_collectionActions,
                                                                           .mixes = *m_mixes,
                                                                           .player = *m_controller,
                                                                           .scanner = *m_scanner,
                                                                           .trackMenu = *m_menu,
                                                                           .navigator = *m_navigator,
                                                                           .settings = &m_player->settings});
    };
    std::unique_ptr<LibraryViewModel> first = make();
    m_navigator->push(Route(Route::Kind::Library));
    QCOMPARE(first->tab(), QStringLiteral("recent"));
    first->setTab(QStringLiteral("songs"));
    first->sortBy(QStringLiteral("Artist"));
    first->sortBy(QStringLiteral("Artist"));
    first->chooseSort(QStringLiteral("covers"));
    first->chooseSort(QStringLiteral("files"));
    first->setTab(QStringLiteral("albums"));
    first->sortBy(QStringLiteral("Title"));
    first.reset();

    // The next run: Library opened afresh shows what the user last chose.
    m_navigator->push(Route(Route::Kind::Settings));
    std::unique_ptr<LibraryViewModel> next = make();
    m_navigator->push(Route(Route::Kind::Library));
    QCOMPARE(next->tab(), QStringLiteral("albums"));
    QCOMPARE(next->albumsSort(), QStringLiteral("Title"));
    QCOMPARE(next->songsSort(), QStringLiteral("Artist"));
    QVERIFY(next->songsReversed());
    QVERIFY(next->songsAsCovers());
    QCOMPARE(next->songsShown(), QStringLiteral("files"));
    // A route that names its tab still opens that tab.
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("artists")}}));
    QCOMPARE(next->tab(), QStringLiteral("artists"));

    // A page the Library no longer has gives way to the usual one.
    m_player->settings.setString(lmp::core::settings::keys::LibraryTab, QStringLiteral("history"));
    m_navigator->push(Route(Route::Kind::Settings));
    m_navigator->push(Route(Route::Kind::Library));
    QCOMPARE(next->tab(), QStringLiteral("recent"));
}

void LibraryViewModelTest::favouriteArtistsAreMarked()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    addSong(QStringLiteral("Two"), QStringLiteral("Mira Vale"), QStringLiteral("Lanterns"), QStringLiteral("Rock"));
    lmp::core::db::FollowedArtistRepository followed(m_player->library.database());
    lmp::core::ArtistFollowService follows(
        {m_modes->session.client, m_modes->session.service, m_modes->modes, followed, *m_gate});
    m_model.reset();
    LibraryViewModel model(LibraryViewModel::Parts{.library = *m_queries,
                                                   .groups = *m_groups,
                                                   .actions = *m_actions,
                                                   .collections = *m_collectionActions,
                                                   .mixes = *m_mixes,
                                                   .player = *m_controller,
                                                   .scanner = *m_scanner,
                                                   .trackMenu = *m_menu,
                                                   .navigator = *m_navigator,
                                                   .follows = &follows});
    model.refresh();
    const auto isFavourite = [&model](const QString& name) {
        return model.artists()->cardAt(model.artists()->rowOf(name)).followed;
    };
    QVERIFY(!isFavourite(QStringLiteral("Mira Vale")));

    lmp::core::FollowableArtist artist;
    artist.identity.name = QStringLiteral("Mira Vale");
    QVERIFY(follows.setFollowed(artist, true).result().isOk());
    QVERIFY(isFavourite(QStringLiteral("Mira Vale")));
    QVERIFY(!isFavourite(QStringLiteral("Night Owls")));
    QVERIFY(follows.setFollowed(artist, false).result().isOk());
    QVERIFY(!isFavourite(QStringLiteral("Mira Vale")));
}

void LibraryViewModelTest::cardsOpenCollectionPages()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    m_navigator->push(Route(Route::Kind::Library));
    m_model->openCard(QStringLiteral("albums"), 0);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Collection);
    QCOMPARE(m_navigator->current().param(QStringLiteral("kind")), QStringLiteral("album"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Late Hours"));
    QVERIFY(!m_navigator->current().param(QStringLiteral("key")).isEmpty());

    m_navigator->back();
    m_model->setTab(QStringLiteral("playlists"));
    m_model->openCard(QStringLiteral("playlists"), 0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("smart-liked"));

    // Rows out of range and unknown tabs do nothing.
    m_navigator->back();
    m_model->openCard(QStringLiteral("albums"), 9);
    m_model->openCard(QStringLiteral("songs"), 0);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Library);
}

void LibraryViewModelTest::songsSortAndFilter()
{
    addSong(QStringLiteral("Bravo"), QStringLiteral("A"), QStringLiteral("X"), QString(), 300);
    addSong(QStringLiteral("Alpha"), QStringLiteral("B"), QStringLiteral("X"), QString(), 100);
    addSong(QStringLiteral("Charlie"), QStringLiteral("C"), QStringLiteral("Y"), QString(), 200);
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("songs")}}));

    m_model->sortBy(QStringLiteral("Title"));
    lmp::ui::TrackListModel* songs = m_model->songs();
    QCOMPARE(songs->trackAt(0).title, QStringLiteral("Alpha"));
    QCOMPARE(songs->trackAt(2).title, QStringLiteral("Charlie"));
    m_model->sortBy(QStringLiteral("Nonsense"));
    QCOMPARE(m_model->songsSort(), QStringLiteral("Title"));

    // The same column again turns it round; the menu's choice does not.
    m_model->sortBy(QStringLiteral("Title"));
    QCOMPARE(songs->trackAt(0).title, QStringLiteral("Charlie"));
    m_model->chooseSort(QStringLiteral("Title"));
    QVERIFY(m_model->songsReversed());

    m_model->setFindText(QStringLiteral("char"));
    QCOMPARE(songs->totalCount(), 1);
    QCOMPARE(songs->trackAt(0).title, QStringLiteral("Charlie"));
    // A search with no match is not an empty library.
    m_model->setFindText(QStringLiteral("zzz"));
    m_model->refresh();
    QCOMPARE(songs->totalCount(), 0);
    QVERIFY(!m_model->empty());

    // Another page starts without it, and the songs are whole again.
    m_model->setTab(QStringLiteral("albums"));
    QVERIFY(m_model->findText().isEmpty());
    QCOMPARE(m_model->albums()->count(), 2);
    QCOMPARE(songs->totalCount(), 3);
}

void LibraryViewModelTest::aNewSongKeepsTheSongsPagesPlace()
{
    constexpr int SongCount = lmp::ui::TrackListModel::PageSize + 20;
    for (int number = 0; number < SongCount; ++number) {
        addSong(QStringLiteral("Song %1").arg(number, 3, 10, QLatin1Char('0')), QStringLiteral("Night Owls"),
                QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    }
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("songs")}}));
    m_model->sortBy(QStringLiteral("Title"));
    lmp::ui::TrackListModel* songs = m_model->songs();
    songs->fetchAll();
    QCOMPARE(songs->count(), SongCount);
    QSignalSpy reset(songs, &QAbstractItemModel::modelReset);

    // A reset would send the page back to its top, with one page of songs.
    addSong(QStringLiteral("Another"), QStringLiteral("Canyon"), QStringLiteral("Valleys"), QStringLiteral("Ambient"));
    m_model->refresh();
    QCOMPARE(reset.count(), 0);
    QCOMPARE(songs->totalCount(), SongCount + 1);
    QCOMPARE(songs->count(), SongCount);
    QCOMPARE(songs->trackAt(0).title, QStringLiteral("Another"));
    songs->fetchAll();
    QCOMPARE(songs->count(), SongCount + 1);
}

void LibraryViewModelTest::downloadsAreToldFromOwnFiles()
{
    addSong(QStringLiteral("Own"), QStringLiteral("A"), QStringLiteral("X"), QString());
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("songs")}}));
    // With nothing downloaded there is nothing to tell apart.
    QVERIFY(m_model->prepareSortMenu());
    const int withoutDownloads = m_model->sortMenu()->count();

    lmp::core::db::TrackRepository::DownloadedTrack saved;
    saved.track = m_player->song(QStringLiteral("Saved"));
    saved.track.sourceUrl = QStringLiteral("https://music.example.test/saved");
    QVERIFY(m_player->tracks.syncDownloadTracks({saved}).isOk());
    m_model->refresh();
    QCOMPARE(m_model->songs()->totalCount(), 2);
    QVERIFY(m_model->prepareSortMenu());
    QCOMPARE(m_model->sortMenu()->count(), withoutDownloads + 3);

    m_model->chooseSort(QStringLiteral("downloads"));
    QCOMPARE(m_model->songs()->totalCount(), 1);
    QCOMPARE(m_model->songs()->trackAt(0).title, QStringLiteral("Saved"));
    QCOMPARE(m_model->title(), QStringLiteral("Downloaded songs"));

    m_model->chooseSort(QStringLiteral("files"));
    QCOMPARE(m_model->songs()->totalCount(), 1);
    QCOMPARE(m_model->songs()->trackAt(0).title, QStringLiteral("Own"));

    m_model->chooseSort(QStringLiteral("all"));
    QCOMPARE(m_model->songs()->totalCount(), 2);
    QCOMPARE(m_model->title(), QStringLiteral("Songs"));
}

void LibraryViewModelTest::anAccountsSongsAreListedToo()
{
    lmp::core::db::Database& database = m_modes->library.database();
    lmp::core::db::LibraryQueries queries(database);
    lmp::core::db::GroupQueries groups(database);
    lmp::core::db::TrackRepository tracks(database);
    Track file;
    file.title = QStringLiteral("Own");
    QVERIFY(tracks.upsertLocalTrack(file, QStringLiteral("local|Own")).isOk());

    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    QVERIFY(m_modes->modes.setMode(lmp::core::mode::SourceMode::Account));
    Track online;
    online.title = QStringLiteral("Online");
    online.sourceKind = QStringLiteral("remote");
    online.origin = QStringLiteral("account");
    online.remoteId = QStringLiteral("song-1");
    online.sourceUrl = QStringLiteral("https://music.example.test/song-1");
    QVERIFY(m_modes->accounts.ensureAccountTrack(QStringLiteral("owner-a"), online).isOk());

    // Downloads were chosen while there was no account; an account has a page for them.
    m_player->settings.setString(lmp::core::settings::keys::LibrarySongsShown, QStringLiteral("downloads"));
    LibraryViewModel model(LibraryViewModel::Parts{.library = queries,
                                                   .groups = groups,
                                                   .actions = *m_actions,
                                                   .collections = *m_collectionActions,
                                                   .mixes = *m_mixes,
                                                   .player = *m_controller,
                                                   .scanner = *m_scanner,
                                                   .trackMenu = *m_menu,
                                                   .navigator = *m_navigator,
                                                   .mode = &m_modes->modes,
                                                   .settings = &m_player->settings});
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("songs")}}));
    QCOMPARE(model.tab(), QStringLiteral("songs"));
    QCOMPARE(model.title(), QStringLiteral("Songs"));
    QCOMPARE(model.songs()->totalCount(), 2);

    QVERIFY(model.prepareSortMenu());
    model.chooseSort(QStringLiteral("files"));
    QCOMPARE(model.songs()->totalCount(), 1);
    QCOMPARE(model.songs()->trackAt(0).title, QStringLiteral("Own"));
}

void LibraryViewModelTest::albumsSortAndAreFound()
{
    addSong(QStringLiteral("One"), QStringLiteral("Canyon"), QStringLiteral("Beta"), QString());
    addSong(QStringLiteral("Two"), QStringLiteral("Aurora"), QStringLiteral("Gamma"), QString());
    addSong(QStringLiteral("Three"), QStringLiteral("Birch"), QStringLiteral("alpha"), QString());
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("albums")}}));

    m_model->sortBy(QStringLiteral("Title"));
    QCOMPARE(titles(*m_model->albums()), (QStringList{QStringLiteral("alpha"), QStringLiteral("Beta"), QStringLiteral("Gamma")}));
    m_model->sortBy(QStringLiteral("Artist"));
    QCOMPARE(titles(*m_model->albums()), (QStringList{QStringLiteral("Gamma"), QStringLiteral("alpha"), QStringLiteral("Beta")}));
    QVERIFY(m_model->prepareSortMenu());
    QCOMPARE(m_model->sortMenu()->count(), 3);
    QCOMPARE(m_model->sortMenu()->index(2).data(lmp::ui::MenuItemListModel::IconNameRole).toString(), QStringLiteral("check"));

    // By its name or its artist.
    m_model->setFindText(QStringLiteral("can"));
    QCOMPARE(titles(*m_model->albums()), QStringList{QStringLiteral("Beta")});
}

void LibraryViewModelTest::recentlyAddedGroupsTheNewestAlbums()
{
    using lmp::ui::AddedWhen;
    const QDateTime now(QDate(2026, 11, 23), QTime(1, 0));
    const auto secondsAt = [](const QDateTime& time) { return time.toSecsSinceEpoch(); };
    QCOMPARE(lmp::ui::addedWhen(secondsAt(now.addSecs(-1800)), now), AddedWhen::Today);
    // Yesterday evening is another day, however few hours ago.
    QCOMPARE(lmp::ui::addedWhen(secondsAt(now.addSecs(-3 * 3600)), now), AddedWhen::ThisWeek);
    QCOMPARE(lmp::ui::addedWhen(secondsAt(now.addDays(-8)), now), AddedWhen::ThisMonth);
    QCOMPARE(lmp::ui::addedWhen(secondsAt(now.addDays(-40)), now), AddedWhen::Earlier);
    QCOMPARE(lmp::ui::addedWhen(0, now), AddedWhen::Earlier);

    addSong(QStringLiteral("One"), QStringLiteral("Canyon"), QStringLiteral("Beta"), QString());
    addSong(QStringLiteral("Two"), QStringLiteral("Aurora"), QStringLiteral("Gamma"), QString());
    m_navigator->push(Route(Route::Kind::Library));
    QCOMPARE(m_model->recentCount(), 2);
    QCOMPARE(m_model->recentGroups().size(), 4);
    m_model->setFindText(QStringLiteral("gam"));
    QCOMPARE(m_model->recentCount(), 1);
}

void LibraryViewModelTest::seeAllMixesShowsOnlyMixes()
{
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("playlists")},
                                                   {QStringLiteral("filter"), QStringLiteral("auto")}}));
    QVERIFY(m_model->onlyMixes());
    QCOMPARE(m_model->title(), QStringLiteral("Made for you"));
    m_navigator->push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("playlists")}}));
    QVERIFY(!m_model->onlyMixes());
    QCOMPARE(m_model->title(), QStringLiteral("Playlists"));
}

void LibraryViewModelTest::likingUpdatesFavourites()
{
    addSong(QStringLiteral("One"), QStringLiteral("A"), QStringLiteral("X"), QString());
    m_model->refresh();
    QCOMPARE(m_model->playlists()->cardAt(0).subtitle, QStringLiteral("0 songs"));
    m_model->likeSong(QStringLiteral("songs"), 0);
    QCOMPARE(m_model->playlists()->cardAt(0).subtitle, QStringLiteral("1 song"));
    QVERIFY(m_model->songs()->trackAt(0).liked);
}

void LibraryViewModelTest::songMenuGoesToAlbum()
{
    addSong(QStringLiteral("One"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    m_model->refresh();
    m_navigator->push(Route(Route::Kind::Library));
    emit m_actions->albumRequested(m_model->songs()->trackAt(0));
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Collection);
    QCOMPARE(m_navigator->current().param(QStringLiteral("kind")), QStringLiteral("album"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Late Hours"));
}

void LibraryViewModelTest::aFoundCoverReachesTheLibraryAndThePlayer()
{
    // Only this PC's music: a found cover is a file here.
    m_modes->modes.setOnlyThisPc(true);
    for (const QString& title : {QStringLiteral("One"), QStringLiteral("Two")}) {
        addSong(title, QStringLiteral("Mira Sol"), QStringLiteral("Daylight"), QStringLiteral("Pop"));
    }
    lmp::ui::PlayerBarViewModel bar(*m_controller);
    lmp::ui::QueueRailViewModel rail(*m_controller);
    m_controller->playInContext(storedSong(QStringLiteral("One")),
                                {storedSong(QStringLiteral("One")), storedSong(QStringLiteral("Two"))});
    settle();
    m_player->audio.start(200.0);
    const qsizetype opened = m_player->audio.opens.size();
    QSignalSpy newSong(&bar, &lmp::ui::PlayerBarViewModel::songChanged);

    lmp::core::db::FoundDetailsRepository details(m_player->library.database());
    const QByteArray picture = QByteArray::fromHex("ffd8ffe000104a464946") + QByteArray(64, 'x');
    lmp::core::MissingDetailsFinder finder({
        .details = details,
        .covers = *m_artwork,
        .gate = *m_gate,
        .findAlbum =
            [](const lmp::core::AlbumLookup&) {
                return QtFuture::makeReadyValueFuture(lmp::core::Result<lmp::core::FoundAlbum>(
                    lmp::core::FoundAlbum{.title = QStringLiteral("Daylight"), .coverUrl = QStringLiteral("https://covers.example/1")}));
            },
        .fetchPicture =
            [picture](const QString&) { return QtFuture::makeReadyValueFuture(lmp::core::Result<QByteArray>(picture)); },
        .allowed = []() { return true; },
    });
    // As the app wires it.
    connect(&finder, &lmp::core::MissingDetailsFinder::changed, this, [this, &details]() {
        m_model->refresh();
        m_controller->updateTrackDetails([&details](Track& track) { details.fillIn(track); });
    });
    QSignalSpy changed(&finder, &lmp::core::MissingDetailsFinder::changed);
    finder.update();
    QTRY_COMPARE_WITH_TIMEOUT(changed.count(), 1, 8000);

    const QUrl cover = bar.artworkUrl();
    QVERIFY(cover.isLocalFile());
    QVERIFY(QFile::exists(cover.toLocalFile()));
    QCOMPARE(rail.queue()->index(0).data(lmp::ui::QueueListModel::ArtworkUrlRole).toUrl(), cover);
    QCOMPARE(m_model->songs()->index(0).data(lmp::ui::TrackListModel::ArtworkUrlRole).toUrl(), cover);
    QCOMPARE(m_model->albums()->count(), 1);
    QCOMPARE(m_model->albums()->cardAt(0).artworkUrl, cover);
    // The song that plays went on as it was.
    QCOMPARE(m_player->audio.opens.size(), opened);
    QCOMPARE(newSong.count(), 0);
}

QTEST_MAIN(LibraryViewModelTest)
#include "tst_library_view_model.moc"
