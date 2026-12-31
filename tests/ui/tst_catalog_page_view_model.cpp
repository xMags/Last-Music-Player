#include <QCoreApplication>
#include <QObject>
#include <QPromise>
#include <QSignalSpy>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <memory>
#include <optional>

#include "../core/CatalogFixtures.h"
#include "../core/DailyListsFixture.h"
#include "../core/FakePlaybackClock.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "core/account/AccountLibraryEditor.h"
#include "core/account/MusicSyncService.h"
#include "core/addon/AddonHomeRows.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/db/AccountOutboxRepository.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/home/ServedWorld.h"
#include "core/library/CollectionActions.h"
#include "core/library/LinkImportService.h"
#include "core/library/SavedAlbums.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/melometa/DailyLists.h"
#include "core/remote/RemoteMusicService.h"
#include "ui/catalog/AlbumLinkOpener.h"
#include "ui/catalog/CatalogPageViewModel.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::test::FakeHttpTransport;
using lmp::ui::AlbumLinkOpener;
using lmp::ui::Navigator;
using lmp::ui::Route;

namespace {

const QString kSongAlbumPath = QStringLiteral("/v1/music/catalog/songs/album");
const QString kSinglesPath = QStringLiteral("/v1/music/catalog/artists/detail/view/singles");

const QString kDiscoveryPath = QStringLiteral("/v1/music/catalog/discovery");
const QString kChartPath = QStringLiteral("/v1/music/catalog/charts");

// The chart of the genre "18", with `songs` songs.
QByteArray genreChart(int songs)
{
    QStringList items;
    for (int n = 1; n <= songs; ++n) {
        items.append(QStringLiteral("{'resourceType':'song','catalogId':'%1','title':'Song %1','artistName':'A',"
                                    "'sourceUrl':'https://music.example.test/%1'}").arg(n));
    }
    const QString chart = QStringLiteral(
        "{'descriptor':{'kind':'genre','id':'18','name':'Hip-Hop/Rap','title':'Top Hip-Hop Songs','resourceType':'song'},"
        "'items':[%1]}").arg(items.join(QLatin1Char(',')));
    return lmp::test::json(chart.toUtf8().constData());
}

// One song of a longer genre chart.
QByteArray genreChartPage(int song, const QString& nextOffset)
{
    const QString page = QStringLiteral(
        "{'descriptor':{'kind':'genre','id':'18','name':'Hip-Hop/Rap','title':'Top Hip-Hop Songs','resourceType':'song'},"
        "'items':[{'resourceType':'song','catalogId':'%1','title':'Song %1','artistName':'A',"
        "'sourceUrl':'https://music.example.test/%1'}],'nextOffset':%2}").arg(QString::number(song), nextOffset);
    return lmp::test::json(page.toUtf8().constData());
}

// A provider release page of `songs` songs.
lmp::core::catalog::Detail releasePage(const QString& id, int songs)
{
    lmp::core::catalog::Detail detail;
    detail.item.catalogId = id;
    detail.item.type = lmp::core::catalog::ResourceType::Album;
    detail.item.title = QStringLiteral("Release ") + id;
    detail.item.sourceUrl = QStringLiteral("https://music.example.test/release/") + id;
    for (int n = 1; n <= songs; ++n) {
        lmp::core::Track track;
        track.sourceKind = QStringLiteral("remote");
        track.remoteId = id + QStringLiteral("-song-%1").arg(n);
        track.title = QStringLiteral("Song %1").arg(n);
        track.sourceUrl = QStringLiteral("https://music.example.test/") + track.remoteId;
        detail.tracks.append(track);
    }
    return detail;
}

[[nodiscard]] lmp::core::catalog::CatalogItem tileOf(const QString& id, const QString& title,
                                                     lmp::core::catalog::PlaylistGroup leadsTo)
{
    lmp::core::catalog::CatalogItem tile;
    tile.catalogId = id;
    tile.type = lmp::core::catalog::ResourceType::Playlist;
    tile.title = title;
    tile.leadsTo = leadsTo;
    return tile;
}

struct PageFixture {
    PageFixture()
        : outbox(modes.library.database())
        , sync({.transport = modes.session.client,
                .session = modes.session.service,
                .mode = modes.modes,
                .accounts = modes.accounts,
                .outbox = outbox,
                .settings = modes.session.settings,
                .gate = modes.session.gate,
                .clock = clock,
                .nowUtc = [] { return QStringLiteral("2026-11-25T10:00:00Z"); }})
        , editor({.client = modes.session.client,
                  .session = modes.session.service,
                  .mode = modes.modes,
                  .accounts = modes.accounts,
                  .outbox = outbox,
                  .sync = sync,
                  .gate = modes.session.gate,
                  .nowUtc = [] { return QStringLiteral("2026-11-25T10:00:00Z"); },
                  .newEventId = [] { return QStringLiteral("{EVENT}"); }})
        , catalogClient(modes.session.client)
        , catalog({catalogClient, modes.session.service, modes.accounts, modes.session.settings, clock,
                   lmp::test::testTags()})
        , controller(player.makeController())
        , collections(player.library.database())
        , groups(player.library.database())
        , actions(lmp::core::TrackActions::Dependencies{*controller, player.tracks, collections, groups, modes.modes,
                                                         gate, &editor})
        , remote({modes.modes, modes.session.service, modes.session.client, catalogClient})
        , importer({remote, player.tracks, collections, gate})
        , collectionActions(collections, gate)
        , savedAlbums(importer, collections, collectionActions)
        , dailyLists(dailyFolder.filePath(QStringLiteral("daily.json")))
        , servedWorld(catalog)
        , addonRows({modes.addons, modes.addonClient, modes.modes, clock})
        , menu(actions)
        , page({.catalog = catalog,
                .editor = editor,
                .actions = actions,
                .trackMenu = menu,
                .navigator = navigator,
                .providerPages = [] { return true; },
                .providerAlbum =
                    [this](const lmp::core::account::LibraryArtistIdentity& identity, const QString&) {
                        ++releaseLoads;
                        if (heldRelease) {
                            return heldRelease->future();
                        }
                        return QtFuture::makeReadyValueFuture(
                            lmp::core::Result<lmp::core::catalog::Detail>(releasePage(identity.catalogId, 1)));
                    },
                .savedAlbums = &savedAlbums,
                .dailyLists = &dailyLists,
                .addonsInUse = [this] { return modes.modes.mode() == lmp::core::mode::SourceMode::Addons; },
                .servedWorld = &servedWorld,
                .addonRows = &addonRows})
    {
    }

    void useAccount()
    {
        modes.modes.start();
        QVERIFY(modes.validate(QStringLiteral("owner-a")));
        QVERIFY(modes.modes.setMode(lmp::core::mode::SourceMode::Account));
        QCoreApplication::processEvents();
    }

    // Opens a genre of the account's server.
    void showServersGenre(const QString& name)
    {
        useAccount();
        navigator.push(lmp::ui::catalog_routes::routeForServedTile(
            tileOf(QStringLiteral("g-1"), name, lmp::core::catalog::PlaylistGroup::Mood)));
    }

    // With the charts of two genres.
    [[nodiscard]] bool answerDiscovery()
    {
        return modes.session.transport.answer(
            kDiscoveryPath,
            FakeHttpTransport::ok(lmp::test::json(
                "{'region':'in','regionName':'India','shelves':[{'id':'s','title':'New','resourceType':'album','items':"
                "[{'catalogId':'a1','resourceType':'album','name':'A'}]}],'charts':["
                "{'kind':'genre','id':'14','name':'Pop','title':'Top Pop Songs','resourceType':'song'},"
                "{'kind':'genre','id':'18','name':'Hip-Hop/Rap','title':'Top Hip-Hop Songs','resourceType':'song'}]}")));
    }

    int releaseLoads = 0;
    // While set, releases are answered only when the test finishes it.
    std::optional<QPromise<lmp::core::Result<lmp::core::catalog::Detail>>> heldRelease;

    lmp::test::ModeServiceFixture modes;
    lmp::core::db::AccountOutboxRepository outbox;
    FakePlaybackClock clock;
    lmp::core::account::MusicSyncService sync;
    lmp::core::account::AccountLibraryEditor editor;
    lmp::core::catalog::CatalogClient catalogClient;
    lmp::core::catalog::CatalogService catalog;
    PlayerFixture player;
    std::unique_ptr<lmp::core::PlayerController> controller;
    lmp::core::db::CollectionRepository collections;
    lmp::core::db::GroupQueries groups;
    lmp::core::UserDataOperationGate gate;
    lmp::core::TrackActions actions;
    lmp::core::remote::RemoteMusicService remote;
    lmp::core::LinkImportService importer;
    lmp::core::CollectionActions collectionActions;
    lmp::core::SavedAlbums savedAlbums;
    QTemporaryDir dailyFolder;
    lmp::core::melometa::DailyListsStore dailyLists;
    lmp::core::home::ServedWorld servedWorld;
    lmp::core::addon::AddonHomeRows addonRows;
    lmp::ui::TrackMenuController menu;
    Navigator navigator;
    lmp::ui::CatalogPageViewModel page;
};

const QString kLinkedAlbumPath = QStringLiteral("/v1/music/catalog/albums/album1");

// An album of two songs, as a server's catalogue answers it.
FakeHttpTransport::Outcome linkedAlbum()
{
    return FakeHttpTransport::ok(lmp::test::json(
        "{'album':{'resourceType':'album','catalogId':'album1','title':'Harbour Lights','artistName':'Mira Sol'},"
        "'tracks':[{'resourceType':'song','id':'song1','catalogId':'song1','title':'One','artistName':'Mira Sol',"
        "'sourceUrl':'https://music.example.test/song1'},"
        "{'resourceType':'song','id':'song2','catalogId':'song2','title':'Two','artistName':'Mira Sol',"
        "'sourceUrl':'https://music.example.test/song2'}]}"));
}

AlbumLinkOpener::Dependencies linksOf(PageFixture& fixture)
{
    return {.navigator = fixture.navigator,
            .page = fixture.page,
            .catalogueReady = [&fixture] { return fixture.modes.modes.capabilities().browseCatalogue; },
            .accountSelected = [&fixture] { return fixture.modes.modes.accountSelected(); }};
}

} // namespace

// The catalogue page's requests and the page the user is on.
class CatalogPageViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void aLateAlbumLookupLeavesTheNewPageAlone();
    void aSingleOnTheSinglesPagePlaysItsSong();
    void anotherAlbumShowsNoCoverWhileItLoads();
    void aSingleSaysSoAboveItsTitle();
    void melometaSavesAlbumsOnThisPc();
    void melometasDailyListsOpenInFull();
    void aPagesSongsCanBeFoundAndSorted();
    void anAddonsRowOpensInFull();
    void aSongsAlbumOpensInMelometaAndCanBeTriedAgain();
    void aLoadingPageKnowsWhatItWillList();
    void aServersMoodListsItsPlaylists();
    void aServersGenreHasItsTopSongs();
    void aGenresTopSongsShowTheirLikes();
    void aChartsHeartsLikeItsSongs();
    void aGenreWithoutAChartHasOnlyPlaylists();
    void aServersCountryListsItsSongs();
    void uploadsShowOneKindAtATime();
    void aPlaylistThePlanLeavesOutSaysSo();
    void aLinkPlaysTheSongItNames();
    void aLinkWaitsForTheAccount();
    void aLinkWithoutAnAccountSaysSo();
};

void CatalogPageViewModelTest::aServersMoodListsItsPlaylists()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    fixture.navigator.push(lmp::ui::catalog_routes::routeForServedTile(
        tileOf(QStringLiteral("m-1"), QStringLiteral("Calm"), lmp::core::catalog::PlaylistGroup::Mood)));
    QVERIFY(fixture.page.loading());
    QCOMPARE(fixture.page.expected(), QStringLiteral("playlist"));
    // Its head is there before its playlists are.
    QCOMPARE(fixture.page.tileKind(), QStringLiteral("mood"));
    QCOMPARE(fixture.page.eyebrow(), QStringLiteral("MOOD"));

    QVERIFY(fixture.modes.session.transport.answer(
        QStringLiteral("/v1/music/catalog/moods/m-1"),
        FakeHttpTransport::ok(R"({"title":"Calm","playlists":[)"
                              R"({"resourceType":"playlist","catalogId":"list-1","title":"Slow evening"}]})")));
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.eyebrow(), QStringLiteral("MOOD"));
    QVERIFY(!fixture.page.genreSongs()->pending());
    QVERIFY(fixture.page.showsCards());
    QCOMPARE(fixture.page.cards()->count(), 1);

    // A decade does too, by its first year.
    fixture.navigator.push(lmp::ui::catalog_routes::routeForServedTile(
        tileOf(QStringLiteral("1980"), QStringLiteral("1980s"), lmp::core::catalog::PlaylistGroup::Decade)));
    QVERIFY(fixture.modes.session.transport.answer(
        QStringLiteral("/v1/music/catalog/decades/1980"),
        FakeHttpTransport::ok(R"({"title":"1980s","items":[)"
                              R"({"resourceType":"playlist","catalogId":"list-1","title":"Synth years"},)"
                              R"({"resourceType":"playlist","catalogId":"list-2","title":"Big choruses"}]})")));
    QTRY_COMPARE(fixture.page.cards()->count(), 2);
    QCOMPARE(fixture.page.title(), QStringLiteral("1980s"));
}

void CatalogPageViewModelTest::aServersGenreHasItsTopSongs()
{
    PageFixture fixture;
    fixture.showServersGenre(QStringLiteral("Hip-hop"));
    QCOMPARE(fixture.page.tileKind(), QStringLiteral("genre"));
    QCOMPARE(fixture.page.eyebrow(), QStringLiteral("GENRE"));
    QCOMPARE(fixture.page.tileObject(), QStringLiteral("hip-hop"));
    QVERIFY(fixture.page.genreSongs()->pending());

    QVERIFY(fixture.answerDiscovery());
    QTRY_COMPARE(fixture.modes.session.transport.waitingCount(kChartPath), 1);
    QVERIFY(fixture.modes.session.transport.answer(kChartPath, FakeHttpTransport::ok(genreChart(8))));
    lmp::ui::GenreTopSongs& songs = *fixture.page.genreSongs();
    QTRY_VERIFY(!songs.pending());
    // The first few show, and all of them play.
    QCOMPARE(songs.topSongs()->count(), 6);
    fixture.page.play();
    QCOMPARE(fixture.controller->currentTrack()->title, QStringLiteral("Song 1"));
    // Those after the one that plays.
    QCOMPARE(fixture.controller->visibleQueue().size(), 7);
    songs.playSong(2);
    QCOMPARE(fixture.controller->currentTrack()->title, QStringLiteral("Song 3"));

    songs.openAll();
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::Chart);
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("id")), QStringLiteral("18"));
    // The chart's own page has nothing of the genre's.
    QCOMPARE(fixture.page.tileKind(), QString());
    QCOMPARE(songs.topSongs()->count(), 0);
}

void CatalogPageViewModelTest::aGenresTopSongsShowTheirLikes()
{
    PageFixture fixture;
    fixture.showServersGenre(QStringLiteral("Hip-hop"));
    QVERIFY(fixture.answerDiscovery());
    QTRY_COMPARE(fixture.modes.session.transport.waitingCount(kChartPath), 1);
    QVERIFY(fixture.modes.session.transport.answer(kChartPath, FakeHttpTransport::ok(genreChart(2))));
    lmp::ui::GenreTopSongs& songs = *fixture.page.genreSongs();
    QTRY_COMPARE(songs.topSongs()->count(), 2);
    songs.likeSong(0);
    QVERIFY(songs.topSongs()->trackAt(0).liked);

    // Opened again.
    fixture.navigator.push(Route(Route::Kind::Home));
    fixture.navigator.push(lmp::ui::catalog_routes::routeForServedTile(
        tileOf(QStringLiteral("g-1"), QStringLiteral("Hip-hop"), lmp::core::catalog::PlaylistGroup::Mood)));
    QTRY_COMPARE(songs.topSongs()->count(), 2);
    QVERIFY(songs.topSongs()->trackAt(0).liked);
    QVERIFY(!songs.topSongs()->trackAt(1).liked);
}

void CatalogPageViewModelTest::aChartsHeartsLikeItsSongs()
{
    PageFixture fixture;
    fixture.useAccount();
    FakeHttpTransport& network = fixture.modes.session.transport;
    const Route chart = lmp::ui::catalog_routes::routeForChart(
        {.region = QStringLiteral("in"),
         .kind = lmp::core::catalog::ChartKind::Genre,
         .id = QStringLiteral("18"),
         .resourceType = lmp::core::catalog::ResourceType::Song});
    fixture.navigator.push(chart);
    QTRY_COMPARE(network.waitingCount(kChartPath), 1);
    QVERIFY(network.answer(kChartPath, FakeHttpTransport::ok(genreChartPage(1, QStringLiteral("1")))));
    const lmp::ui::TrackListModel& songs = *fixture.page.tracks();
    QTRY_COMPARE(songs.count(), 1);

    fixture.page.likeSong(0);
    QVERIFY(songs.trackAt(0).liked);

    // More songs leave the hearts as they are.
    fixture.page.loadMore();
    QTRY_COMPARE(network.waitingCount(kChartPath), 1);
    QVERIFY(network.answer(kChartPath, FakeHttpTransport::ok(genreChartPage(2, QStringLiteral("null")))));
    QTRY_COMPARE(songs.count(), 2);
    QVERIFY(songs.trackAt(0).liked);
    QVERIFY(!songs.trackAt(1).liked);

    // So does opening the page again.
    fixture.navigator.push(Route(Route::Kind::Home));
    fixture.navigator.push(chart);
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(songs.trackAt(0).liked);
    fixture.page.likeSong(0);
    QVERIFY(!songs.trackAt(0).liked);
}

void CatalogPageViewModelTest::aGenreWithoutAChartHasOnlyPlaylists()
{
    PageFixture fixture;
    fixture.showServersGenre(QStringLiteral("Jazz"));
    QVERIFY(fixture.answerDiscovery());
    QTRY_VERIFY(!fixture.page.genreSongs()->pending());
    QCOMPARE(fixture.page.genreSongs()->topSongs()->count(), 0);
}

void CatalogPageViewModelTest::aServersCountryListsItsSongs()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    fixture.navigator.push(lmp::ui::catalog_routes::routeForCountryShelf(
        lmp::core::melometa::DailyLists::TopSongs, QStringLiteral("br"),
        {.title = QStringLiteral("Top songs"), .type = lmp::core::catalog::ResourceType::Song}));
    const QByteArray music = lmp::test::json(
        "{'topSongsShelf':{'id':'top-songs','resourceType':'song','items':[{'resourceType':'song','catalogId':'1',"
        "'title':'One','artistName':'A','sourceUrl':'https://music.example.test/1'}]}}");
    QVERIFY(fixture.modes.session.transport.answer(QStringLiteral("/v1/music/catalog/world/br"),
                                                   FakeHttpTransport::ok(music)));
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.error(), QString());
    QCOMPARE(fixture.page.tracks()->count(), 1);
    QVERIFY(fixture.page.info().startsWith(QStringLiteral("Brazil · ")));
}

void CatalogPageViewModelTest::uploadsShowOneKindAtATime()
{
    using lmp::core::catalog::ResourceType;
    const QString path = QStringLiteral("/v1/music/search/all");
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    fixture.navigator.push(lmp::ui::catalog_routes::routeForUploads(QStringLiteral("sky"), ResourceType::Song));
    QVERIFY(fixture.page.loading());
    QCOMPARE(fixture.page.title(), QStringLiteral("Remixes and uploads"));
    QVERIFY(fixture.modes.session.transport.answer(path, FakeHttpTransport::ok(lmp::test::json(
        "{'songs':[],'uploads':{"
        "'songs':[{'id':'uploads:s1','provider':'uploads','title':'One','sourceUrl':'https://uploads.example.test/s1'}],"
        "'albums':[{'catalogId':'uploads-b1','name':'Tape','provider':'uploads','releaseType':'album'},"
        "{'catalogId':'uploads-b2','name':'Reel','provider':'uploads','releaseType':'single'}]}}"))));
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(fixture.page.info().startsWith(QStringLiteral("sky · ")));
    QCOMPARE(fixture.page.uploadKinds(), (QStringList{QStringLiteral("Songs"), QStringLiteral("Albums")}));
    QCOMPARE(fixture.page.uploadKindIndex(), 0);
    QVERIFY(!fixture.page.showsCards());
    QCOMPARE(fixture.page.tracks()->count(), 1);

    // Another kind stays on the page and asks nothing.
    const qsizetype depth = fixture.navigator.depth();
    fixture.page.showUploadKind(1);
    QCOMPARE(fixture.page.uploadKindIndex(), 1);
    QVERIFY(fixture.page.showsCards());
    QCOMPARE(fixture.page.cards()->count(), 2);
    QCOMPARE(fixture.page.tracks()->count(), 0);
    QCOMPARE(fixture.navigator.depth(), depth);
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("type")), QStringLiteral("album"));
    QCOMPARE(fixture.modes.session.transport.requestCount(path), 1);

    // One kind needs no choice, and a kind without any shows the one there is.
    fixture.navigator.push(lmp::ui::catalog_routes::routeForUploads(QStringLiteral("sea"), ResourceType::Song));
    QVERIFY(fixture.modes.session.transport.answer(path, FakeHttpTransport::ok(lmp::test::json(
        "{'songs':[],'uploads':{'artists':[{'catalogId':'uploads-a1','name':'Maker','provider':'uploads'}]}}"))));
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(fixture.page.uploadKinds().isEmpty());
    QCOMPARE(fixture.page.cards()->count(), 1);
}

void CatalogPageViewModelTest::aPlaylistThePlanLeavesOutSaysSo()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    fixture.navigator.push(Route(Route::Kind::ExternalPlaylist, {{QStringLiteral("id"), QStringLiteral("planned-p1")}}));
    QVERIFY(fixture.modes.session.transport.answer(QStringLiteral("/v1/music/catalog/playlists/detail"),
                                                   FakeHttpTransport::failed(lmp::core::FailureKind::Forbidden, 403)));
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.error(), QStringLiteral("Your plan doesn't include this music."));
}

void CatalogPageViewModelTest::aLoadingPageKnowsWhatItWillList()
{
    using lmp::core::catalog::ResourceType;
    namespace routes = lmp::ui::catalog_routes;

    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    // Nothing is answered yet: the page has only its route to go by.
    const auto open = [&fixture](const Route& route) {
        fixture.navigator.push(route);
        return fixture.page.loading();
    };

    QVERIFY(open(routes::routeForShelf(QStringLiteral("new-releases"),
                                       {.title = QStringLiteral("New releases"), .type = ResourceType::Album})));
    QCOMPARE(fixture.page.title(), QStringLiteral("New releases"));
    QCOMPARE(fixture.page.expected(), QStringLiteral("album"));
    QVERIFY(fixture.page.showsCards());

    QVERIFY(open(routes::routeForShelf(QStringLiteral("popular-artists"))));
    QCOMPARE(fixture.page.expected(), QStringLiteral("artist"));
    QVERIFY(open(routes::routeForShelf(QStringLiteral("genre-hip-hop"), {.title = QStringLiteral("Hip-hop")})));
    QCOMPARE(fixture.page.title(), QStringLiteral("Hip-hop"));
    QCOMPARE(fixture.page.expected(), QStringLiteral("song"));
    QVERIFY(!fixture.page.showsCards());

    fixture.heldRelease.emplace();
    fixture.heldRelease->start();
    QVERIFY(open(routes::routeForAlbumIdentity({QStringLiteral("one"), {}, QStringLiteral("Release one"), QStringLiteral("prov")},
                                               QStringLiteral("Mira Sol"))));
    QCOMPARE(fixture.page.title(), QStringLiteral("Release one"));
    QCOMPARE(fixture.page.expected(), QStringLiteral("song"));
    fixture.heldRelease->addResult(releasePage(QStringLiteral("one"), 1));
    fixture.heldRelease->finish();
    QTRY_VERIFY(!fixture.page.loading());
}

void CatalogPageViewModelTest::aSongsAlbumOpensInMelometaAndCanBeTriedAgain()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    lmp::core::Track song;
    song.sourceKind = QStringLiteral("remote");
    song.sourceTag = QStringLiteral("melometa");
    song.album = QStringLiteral("Daylight");
    song.albumCatalogId = QStringLiteral("one");

    // A slow service: the page is loading, under the name already known.
    fixture.heldRelease.emplace();
    fixture.heldRelease->start();
    fixture.page.openProviderAlbumOf(song);
    QTest::qWait(50);
    QVERIFY(fixture.page.loading());
    QCOMPARE(fixture.page.error(), QString());
    QCOMPARE(fixture.page.title(), QStringLiteral("Daylight"));

    fixture.heldRelease->addResult(lmp::core::Failure::of(lmp::core::FailureKind::Timeout));
    fixture.heldRelease->finish();
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(!fixture.page.error().isEmpty());

    fixture.heldRelease.reset();
    fixture.page.retry();
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.error(), QString());
    QCOMPARE(fixture.page.tracks()->count(), 1);
    QCOMPARE(fixture.releaseLoads, 2);
}

void CatalogPageViewModelTest::aSingleSaysSoAboveItsTitle()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    fixture.navigator.push(Route(Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("album")},
                                                              {QStringLiteral("id"), QStringLiteral("333")},
                                                              {QStringLiteral("title"), QStringLiteral("Alone")}}));
    settle();
    QVERIFY(fixture.modes.session.transport.answer(
        QStringLiteral("/v1/music/catalog/albums/333"),
        FakeHttpTransport::ok(R"({"album":{"resourceType":"album","catalogId":"333","title":"Alone",)"
                              R"("artistName":"Mira Sol","releaseType":"single"},"tracks":[]})")));
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.eyebrow(), QStringLiteral("SINGLE"));
    QCOMPARE(fixture.page.byline(), QStringLiteral("Mira Sol"));
}

void CatalogPageViewModelTest::melometaSavesAlbumsOnThisPc()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    fixture.navigator.push(lmp::ui::catalog_routes::routeForAlbumIdentity(
        {QStringLiteral("one"), QStringLiteral("https://music.example.test/release/one"), QStringLiteral("Release one"),
         QStringLiteral("prov")},
        QStringLiteral("Mira Sol")));
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(fixture.page.canSave());
    QVERIFY(!fixture.page.saved());
    const qsizetype asked = fixture.modes.session.transport.requests.size();

    fixture.page.toggleSave();
    QVERIFY(fixture.page.saved());
    fixture.page.toggleSave();
    QVERIFY(!fixture.page.saved());
    // No service heard of it.
    QCOMPARE(fixture.modes.session.transport.requests.size(), asked);
}

void CatalogPageViewModelTest::melometasDailyListsOpenInFull()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    QFile file(fixture.dailyFolder.filePath(QStringLiteral("daily.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::dailyListsJson());
    file.close();

    fixture.navigator.push(lmp::ui::catalog_routes::routeForShelf(QStringLiteral("genre-hip-hop")));
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.title(), QStringLiteral("Hip-hop"));
    QCOMPARE(fixture.page.eyebrow(), QStringLiteral("GENRE"));
    QCOMPARE(fixture.page.tracks()->count(), 2);

    fixture.navigator.push(lmp::ui::catalog_routes::routeForShelf(QStringLiteral("decade-1980s")));
    QTRY_COMPARE(fixture.page.title(), QStringLiteral("80s"));
    QCOMPARE(fixture.page.eyebrow(), QStringLiteral("DECADE"));

    // Another country's list than Home's.
    QFile india(fixture.dailyFolder.filePath(QStringLiteral("daily-in.json")));
    QVERIFY(india.open(QIODevice::WriteOnly));
    india.write(lmp::test::countryListsJson());
    india.close();
    fixture.navigator.push(lmp::ui::catalog_routes::routeForCountryShelf(QStringLiteral("top-songs"), QStringLiteral("in")));
    QTRY_VERIFY(fixture.page.info().startsWith(QStringLiteral("India · ")));
    QCOMPARE(fixture.page.tracks()->count(), 1);

    // A list that left with a newer file.
    fixture.navigator.push(lmp::ui::catalog_routes::routeForShelf(QStringLiteral("genre-polka")));
    QTRY_VERIFY(!fixture.page.error().isEmpty());
}

void CatalogPageViewModelTest::aPagesSongsCanBeFoundAndSorted()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    QFile file(fixture.dailyFolder.filePath(QStringLiteral("daily.json")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::dailyListsJson());
    file.close();
    fixture.navigator.push(lmp::ui::catalog_routes::routeForShelf(QStringLiteral("genre-hip-hop")));
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(fixture.page.canArrange());
    QCOMPARE(fixture.page.sorts().size(), 4);

    const auto titles = [&fixture] {
        QStringList shown;
        for (const lmp::core::Track& song : fixture.page.tracks()->tracks()) {
            shown.append(song.title);
        }
        return shown;
    };
    const QStringList ownOrder = titles();
    QCOMPARE(ownOrder.size(), 2);
    const QString info = fixture.page.info();

    QStringList byTitle = ownOrder;
    byTitle.sort(Qt::CaseInsensitive);
    fixture.page.setSort(1);
    QCOMPARE(titles(), byTitle);

    // The page still speaks of all its songs while some are looked for.
    fixture.page.setFindText(ownOrder.last());
    QCOMPARE(titles(), QStringList{ownOrder.last()});
    QCOMPARE(fixture.page.info(), info);
    QVERIFY(fixture.page.canArrange());

    fixture.page.setFindText({});
    fixture.page.setSort(0);
    QCOMPARE(titles(), ownOrder);

    // Another page starts afresh.
    fixture.page.setSort(1);
    fixture.navigator.push(lmp::ui::catalog_routes::routeForShelf(QStringLiteral("decade-1980s")));
    QTRY_COMPARE(fixture.page.title(), QStringLiteral("80s"));
    QCOMPARE(fixture.page.sort(), 0);
}

void CatalogPageViewModelTest::anAddonsRowOpensInFull()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    FakeHttpTransport& network = fixture.modes.session.transport;
    network.script(QStringLiteral("/manifest"), FakeHttpTransport::ok(
        R"({"name":"Attic","contract":1,"capabilities":["match","stream","home"]})"));
    network.script(QStringLiteral("/v1/match"), FakeHttpTransport::failed(lmp::core::FailureKind::InvalidResponse, 400));
    network.script(QStringLiteral("/v1/home"), FakeHttpTransport::ok(
        R"({"rows":[{"id":"new","title":"New here","songs":[{"id":"a","title":"Blue Sky","artists":["Example Artist"]}]}]})"));
    QVERIFY(lmp::test::ModeServiceFixture::outcomeOf(
                fixture.modes.addons.add(QStringLiteral("http://127.0.0.1:4680"), QStringLiteral("key"))).has_value());
    QTRY_COMPARE(fixture.addonRows.rows().size(), 1);

    const Route route = lmp::ui::catalog_routes::routeForShelf(fixture.addonRows.rows().first().key);
    fixture.navigator.push(route);
    QVERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.title(), QStringLiteral("New here"));
    QVERIFY(fixture.page.info().startsWith(QStringLiteral("Attic · ")));
    QCOMPARE(fixture.page.tracks()->count(), 1);

    // Its addon is gone.
    fixture.navigator.back();
    QVERIFY(fixture.modes.addons.removeAll());
    fixture.navigator.push(route);
    QVERIFY(!fixture.page.error().isEmpty());
}

void CatalogPageViewModelTest::anotherAlbumShowsNoCoverWhileItLoads()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    const auto albumAnswer = [](const QString& id) {
        return FakeHttpTransport::ok((QStringLiteral(R"({"album":{"resourceType":"album","catalogId":")") + id
                                      + QStringLiteral(R"(","title":"Album )") + id
                                      + QStringLiteral(R"(","artworkUrl":"https://cdn.example.test/artwork/)") + id
                                      + QStringLiteral(R"(.jpg"},"tracks":[]})"))
                                         .toUtf8());
    };
    const auto openAlbum = [&fixture](const QString& id) {
        fixture.navigator.push(Route(Route::Kind::CatalogDetail, {{QStringLiteral("type"), QStringLiteral("album")},
                                                                  {QStringLiteral("id"), id},
                                                                  {QStringLiteral("title"), QStringLiteral("Album ") + id}}));
    };
    const QString firstPath = QStringLiteral("/v1/music/catalog/albums/111");
    const QString secondPath = QStringLiteral("/v1/music/catalog/albums/222");

    openAlbum(QStringLiteral("111"));
    settle();
    QVERIFY(fixture.modes.session.transport.answer(firstPath, albumAnswer(QStringLiteral("111"))));
    QTRY_VERIFY(!fixture.page.loading());
    const QUrl firstCover = fixture.page.artworkUrl();
    QVERIFY(!firstCover.isEmpty());

    // The next album: no cover (the last one's least of all) until it answers.
    openAlbum(QStringLiteral("222"));
    settle();
    QVERIFY(fixture.page.loading());
    QVERIFY(fixture.page.artworkUrl().isEmpty());
    QVERIFY(fixture.modes.session.transport.answer(secondPath, albumAnswer(QStringLiteral("222"))));
    QTRY_VERIFY(!fixture.page.loading());
    QVERIFY(!fixture.page.artworkUrl().isEmpty());
    QVERIFY(fixture.page.artworkUrl() != firstCover);
}

void CatalogPageViewModelTest::aSingleOnTheSinglesPagePlaysItsSong()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();
    fixture.modes.session.transport.script(
        kSinglesPath, FakeHttpTransport::ok(R"({"items":[{"catalogId":"one","name":"One","provider":"prov",)"
                                            R"("releaseType":"single","sourceUrl":"https://music.example.test/one"}]})"));

    // An artist's Singles & EPs in full, from the provider.
    fixture.navigator.push(Route(Route::Kind::ArtistSection, {{QStringLiteral("section"), QStringLiteral("singles")},
                                                              {QStringLiteral("title"), QStringLiteral("Singles & EPs")},
                                                              {QStringLiteral("artistName"), QStringLiteral("Mira Sol")},
                                                              {QStringLiteral("provider"), QStringLiteral("prov")},
                                                              {QStringLiteral("name"), QStringLiteral("Mira Sol")}}));
    QTRY_VERIFY(!fixture.page.loading());
    QCOMPARE(fixture.page.cards()->items().size(), 1);
    const qsizetype depth = fixture.navigator.depth();

    // A click plays the single's one song; no page opens.
    fixture.page.openCard(0);
    QTRY_VERIFY(fixture.controller->currentTrack().has_value());
    QCOMPARE(fixture.controller->currentTrack()->remoteId, QStringLiteral("one-song-1"));
    QCOMPARE(fixture.navigator.depth(), depth);

    // Its menu is the song's menu.
    QSignalSpy looked(&fixture.page, &lmp::ui::CatalogPageViewModel::cardSongLooked);
    QVERIFY(fixture.page.lookUpCardSong(0));
    QTRY_COMPARE(looked.count(), 1);
    QCOMPARE(looked.first().at(1).toBool(), true);
}

void CatalogPageViewModelTest::aLateAlbumLookupLeavesTheNewPageAlone()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();

    // A song's "Go to album": the page looks the album up.
    fixture.navigator.push(Route(Route::Kind::SourceAlbum, {{QStringLiteral("finding"), QStringLiteral("1")},
                                                            {QStringLiteral("title"), QStringLiteral("Song")},
                                                            {QStringLiteral("artist"), QStringLiteral("Mira Sol")},
                                                            {QStringLiteral("album"), QStringLiteral("Album")}}));
    settle();
    QCOMPARE(fixture.modes.session.transport.requestCount(kSongAlbumPath), 1);

    // The user goes Home before it answers.
    fixture.navigator.push(Route(Route::Kind::Home));
    QVERIFY(fixture.modes.session.transport.answer(
        kSongAlbumPath, FakeHttpTransport::ok(R"({"album":{"provider":"tag-a","catalogId":"123"}})")));
    settle();
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::Home);
}

void CatalogPageViewModelTest::aLinkPlaysTheSongItNames()
{
    PageFixture fixture;
    AlbumLinkOpener links(linksOf(fixture));
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.validate(QStringLiteral("owner-a")));
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Account));
    settle();

    links.open(QStringLiteral("lastmusicplayer://play/album/album1?track=song2"));
    settle();
    QVERIFY(fixture.modes.session.transport.answer(kLinkedAlbumPath, linkedAlbum()));
    QTRY_VERIFY(fixture.controller->currentTrack().has_value());
    QCOMPARE(fixture.controller->currentTrack()->title, QStringLiteral("Two"));
    QCOMPARE(fixture.page.title(), QStringLiteral("Harbour Lights"));

    // The page is there already: the album plays from its start, and no
    // second page opens.
    const qsizetype depth = fixture.navigator.depth();
    links.open(QStringLiteral("lastmusicplayer://play/album/album1"));
    QTRY_COMPARE(fixture.controller->currentTrack()->title, QStringLiteral("One"));
    QCOMPARE(fixture.navigator.depth(), depth);
}

void CatalogPageViewModelTest::aLinkWaitsForTheAccount()
{
    PageFixture fixture;
    bool ready = false;
    AlbumLinkOpener::Dependencies dependencies = linksOf(fixture);
    dependencies.catalogueReady = [&ready] { return ready; };
    dependencies.accountSelected = [] { return true; };
    AlbumLinkOpener links(std::move(dependencies));

    links.open(QStringLiteral("lastmusicplayer://open/album/album1"));
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::Home);

    ready = true;
    links.followWaiting();
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::CatalogDetail);
    QCOMPARE(fixture.navigator.current().param(QStringLiteral("id")), QStringLiteral("album1"));

    // Followed once: later changes of the account open nothing more.
    const qsizetype depth = fixture.navigator.depth();
    links.followWaiting();
    QCOMPARE(fixture.navigator.depth(), depth);
}

void CatalogPageViewModelTest::aLinkWithoutAnAccountSaysSo()
{
    PageFixture fixture;
    fixture.modes.modes.start();
    QVERIFY(fixture.modes.modes.setMode(lmp::core::mode::SourceMode::Addons));
    AlbumLinkOpener links(linksOf(fixture));
    const QSignalSpy refused(&links, &AlbumLinkOpener::refused);

    links.open(QStringLiteral("lastmusicplayer://open/album/album1"));
    QCOMPARE(refused.count(), 1);
    QCOMPARE(fixture.navigator.current().kind(), Route::Kind::Home);

    // Any other text is no link, and nothing to talk about.
    links.open(QStringLiteral("https://example.test/album/album1"));
    QCOMPARE(refused.count(), 1);
}

QTEST_GUILESS_MAIN(CatalogPageViewModelTest)
#include "tst_catalog_page_view_model.moc"
