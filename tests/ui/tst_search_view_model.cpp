#include <QFile>
#include <QObject>
#include <QPromise>
#include <QSet>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <utility>

#include "../core/CatalogFixtures.h"
#include "../core/FakePlaybackClock.h"
#include "../core/ModeServiceFixture.h"
#include "../core/PlayerFixture.h"
#include "../core/SongListFixture.h"
#include "core/catalog/BroadcastSource.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/catalog/OnlineSearch.h"
#include "core/db/CollectionRepository.h"
#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/library/RecentSearches.h"
#include "core/library/TrackActions.h"
#include "core/library/UserDataOperationGate.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaSearch.h"
#include "core/melometa/SongListStore.h"
#include "core/model/CatalogSourceKey.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/search/SearchSource.h"
#include "ui/search/SearchViewModel.h"
#include "ui/tracks/TrackMenuController.h"

using lmp::core::SearchEntry;
using lmp::core::Track;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::OnlineResults;
using lmp::core::catalog::OnlineSearch;
using lmp::core::catalog::Progress;
using lmp::core::catalog::ResourceType;
using lmp::ui::Navigator;
using lmp::ui::Route;
using lmp::ui::SearchHits;
using lmp::ui::SearchSource;
using lmp::ui::SearchViewModel;

namespace {

// Holds every search until the test answers it, in any order.
class SlowSource final : public SearchSource {
public:
    struct Pending {
        QString query;
        Done done;
    };

    void search(const QString& query, Done done) override { pending.append({query, std::move(done)}); }

    QList<Pending> pending;
};

// Answers from the real library, or holds the answer when slow.
class SwitchableSource final : public SearchSource {
public:
    SwitchableSource(SearchSource& local, SlowSource& slow)
        : m_local(local)
        , m_slow(slow)
    {
    }

    void search(const QString& query, Done done) override
    {
        if (slow) {
            m_slow.search(query, std::move(done));
        } else {
            m_local.search(query, std::move(done));
        }
    }

    bool slow = false;

private:
    SearchSource& m_local;
    SlowSource& m_slow;
};

// The addons' search: says what the test tells it to, when it tells it to.
class FakeOnlineSearch final : public OnlineSearch {
public:
    void start(const QString& query, OnResults onResults) override
    {
        asked = query;
        m_onResults = std::move(onResults);
    }
    void cancel() override { m_onResults = {}; }
    void retryAlbums() override {}

    void answer(const OnlineResults& results) { m_onResults(results); }

    QString asked;

private:
    OnResults m_onResults;
};

// Live radio that answers when the test tells it to.
class LateStations final : public lmp::core::catalog::BroadcastSource {
public:
    QFuture<PopularPodcasts> popularPodcasts(const QString&, const QString&) override
    {
        return QtFuture::makeReadyValueFuture(PopularPodcasts(lmp::core::catalog::PodcastChart{}));
    }
    QFuture<Podcasts> podcastsNamed(const QString&) override
    {
        return QtFuture::makeReadyValueFuture(Podcasts(QList<lmp::core::catalog::CatalogItem>()));
    }
    QFuture<Stations> popularStations(const QString&) override { return stationsNamed({}); }
    QFuture<Stations> stationsNamed(const QString&) override
    {
        m_pending = QPromise<Stations>();
        m_pending.start();
        return m_pending.future();
    }

    [[nodiscard]] QPromise<Stations> takePending() { return std::move(m_pending); }
    void answer(const QString& title) { answer(m_pending, title); }

    static void answer(QPromise<Stations>& asked, const QString& title)
    {
        Track station;
        station.title = title;
        station.sourceKind = QStringLiteral("remote");
        station.sourceUrl =
            QStringLiteral("https://radiometa.addon.invalid/stations/960cf833-0601-11e8-ae97-52543be04c81");
        asked.addResult(Stations(QList<Track>{station}));
        asked.finish();
    }

private:
    QPromise<Stations> m_pending;
};

CatalogItem online(ResourceType type, const QString& title)
{
    CatalogItem item;
    item.type = type;
    item.title = title;
    item.catalogId = title;
    return item;
}

Track onlineSong(const QString& title)
{
    Track song;
    song.title = title;
    song.artist = QStringLiteral("Somebody");
    song.sourceTag = QStringLiteral("provider");
    song.sourceUrl = QStringLiteral("https://songs.test/") + title;
    return song;
}

// All that was asked for has been answered.
OnlineResults finished(OnlineResults results)
{
    results.songs = Progress::Done;
    results.artists = Progress::Done;
    results.albums = Progress::Done;
    return results;
}

OnlineResults withSongs(const QStringList& titles)
{
    OnlineResults results;
    for (const QString& title : titles) {
        results.found.songs.append(onlineSong(title));
    }
    return results;
}

} // namespace

// Browse and search: the landing, grouped results, the top result, tabs, and
// stale answers dropped.
class SearchViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void searchingAnswersAtOnce();
    void resultsAreGrouped();
    void topResultPrefersAnExactName();
    void staleAnswersNeverReplaceNewerOnes();
    void clearingReturnsToTheLanding();
    void searchesAndWhatTheyLedToAreRemembered();
    void resultsComeInTabs();
    void categoriesOpenGenresOrSearch();
    void anAccountWithoutACatalogueShowsOnlyItsOwnGenres();
    void cardsOpenTheirPages();
    void providerSongsJoinLocalResults();
    void melometaSongsFollowTheLibrarys();
    void theLastResultsStayUntilSomethingIsFound();
    void placeholdersFollowWhenNothingIsFoundForLong();
    void whatIsStillAskedForKeepsItsPlace();
    void theTopResultStaysOnceShown();
    void ownPlaylistsComeWithTheFoundOnes();
    void aServersVideosAndPodcastsStandApart();
    void remixesAndUploadsHaveARow();
    void stationsJoinAServersSearch();
    void cardsSayWhoseMenuTheyHave();
    void podcastsJoinTheBuiltInServicesSearch();
    void theServicesSongsShowTheirLikes();

private:
    // A view model that searches the addons through m_online.
    [[nodiscard]] std::unique_ptr<SearchViewModel> makeAddonSearch();
    void addSong(const QString& title, const QString& artist, const QString& album, const QString& genre);
    void type(const QString& query);

    std::unique_ptr<PlayerFixture> m_player;
    std::unique_ptr<lmp::test::ModeServiceFixture> m_modes;
    std::unique_ptr<lmp::core::PlayerController> m_controller;
    std::unique_ptr<lmp::core::db::LibraryQueries> m_queries;
    std::unique_ptr<lmp::core::db::CollectionRepository> m_collections;
    std::unique_ptr<lmp::core::db::GroupQueries> m_groups;
    std::unique_ptr<lmp::core::UserDataOperationGate> m_gate;
    std::unique_ptr<lmp::core::TrackActions> m_actions;
    std::unique_ptr<lmp::ui::LocalSearchSource> m_local;
    std::unique_ptr<SlowSource> m_slow;
    std::unique_ptr<SwitchableSource> m_source;
    std::unique_ptr<lmp::ui::TrackMenuController> m_menu;
    std::unique_ptr<Navigator> m_navigator;
    std::unique_ptr<lmp::core::RecentSearches> m_recent;
    std::unique_ptr<SearchViewModel> m_search;
    FakeOnlineSearch m_online;
};

void SearchViewModelTest::init()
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
    m_local = std::make_unique<lmp::ui::LocalSearchSource>(*m_queries, *m_groups);
    m_slow = std::make_unique<SlowSource>();
    m_source = std::make_unique<SwitchableSource>(*m_local, *m_slow);
    m_menu = std::make_unique<lmp::ui::TrackMenuController>(*m_actions);
    m_navigator = std::make_unique<Navigator>();
    m_recent = std::make_unique<lmp::core::RecentSearches>(m_player->settings, [] { return QStringLiteral("here"); });
    m_search = std::make_unique<SearchViewModel>(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator});

    addSong(QStringLiteral("Night Drive"), QStringLiteral("Night Owls"), QStringLiteral("Late Hours"), QStringLiteral("Rock"));
    addSong(QStringLiteral("City Glow"), QStringLiteral("Night Owls"), QStringLiteral("City Lights"), QStringLiteral("Rock"));
    addSong(QStringLiteral("Desert Wind"), QStringLiteral("Canyon"), QStringLiteral("Valleys"), QStringLiteral("Ambient"));
}

void SearchViewModelTest::cleanup()
{
    m_search.reset();
    m_recent.reset();
    m_navigator.reset();
    m_menu.reset();
    m_source.reset();
    m_slow.reset();
    m_local.reset();
    m_actions.reset();
    m_gate.reset();
    m_groups.reset();
    m_collections.reset();
    m_queries.reset();
    m_controller.reset();
    m_modes.reset();
    m_player.reset();
}

void SearchViewModelTest::addSong(const QString& title, const QString& artist, const QString& album,
                                  const QString& genre)
{
    Track track = m_player->song(title);
    track.artist = artist;
    track.album = album;
    track.genre = genre;
    QVERIFY(m_player->tracks.upsertLocalTrack(track, lmp::core::catalogSourceKey(track)).isOk());
}

void SearchViewModelTest::type(const QString& query)
{
    m_search->search(query);
    QTRY_VERIFY_WITH_TIMEOUT(m_search->state() != QLatin1StringView("landing")
                                 && m_search->state() != QLatin1StringView("searching"),
                             2000);
}

void SearchViewModelTest::searchingAnswersAtOnce()
{
    QCOMPARE(m_search->state(), QStringLiteral("landing"));
    m_search->search(QStringLiteral(" night "));
    QCOMPARE(m_search->state(), QStringLiteral("results"));
    QCOMPARE(m_search->query(), QStringLiteral("night"));
    QCOMPARE(m_search->generation(), 1u);
    QCOMPARE(m_search->songs()->count(), 2);

    m_search->search(QStringLiteral("zzz"));
    QCOMPARE(m_search->state(), QStringLiteral("empty"));
}

void SearchViewModelTest::resultsAreGrouped()
{
    QVERIFY(m_actions->addToNewPlaylist(m_player->song(QStringLiteral("Night Drive")), QStringLiteral("Night mix")));
    type(QStringLiteral("night"));
    QCOMPARE(m_search->songs()->count(), 2);
    QCOMPARE(m_search->topSongs()->count(), 2);
    // Artists and albums from the song hits that match by name.
    QCOMPARE(m_search->artists()->count(), 1);
    QCOMPARE(m_search->artists()->cardAt(0).title, QStringLiteral("Night Owls"));
    QCOMPARE(m_search->artists()->cardAt(0).kind, QStringLiteral("artist"));
    QCOMPARE(m_search->playlists()->count(), 1);
    QCOMPARE(m_search->playlists()->cardAt(0).title, QStringLiteral("Night mix"));

    // All songs sort without a new search.
    const quint64 generation = m_search->generation();
    m_search->setSongSort(1);
    QCOMPARE(m_search->songs()->trackAt(0).title, QStringLiteral("City Glow"));
    QCOMPARE(m_search->generation(), generation);
}

void SearchViewModelTest::topResultPrefersAnExactName()
{
    type(QStringLiteral("canyon"));
    QCOMPARE(m_search->topKind(), QStringLiteral("artist"));
    QCOMPARE(m_search->topTitle(), QStringLiteral("Canyon"));
    m_search->openTop();
    QCOMPARE(m_navigator->current().param(QStringLiteral("kind")), QStringLiteral("artist"));

    m_search->search(QStringLiteral("desert"));
    QCOMPARE(m_search->topKind(), QStringLiteral("song"));
    QCOMPARE(m_search->topTitle(), QStringLiteral("Desert Wind"));
    m_search->openTop();
    settle();
    QCOMPARE(lastOpenedTitle(m_player->audio), QStringLiteral("Desert Wind"));
}

void SearchViewModelTest::staleAnswersNeverReplaceNewerOnes()
{
    m_source->slow = true;
    m_search->search(QStringLiteral("night"));
    QCOMPARE(m_search->state(), QStringLiteral("searching"));
    m_search->search(QStringLiteral("desert"));
    QCOMPARE(m_slow->pending.size(), 2);

    // The newer answer arrives first, then the older one: it is dropped.
    SearchHits desert;
    desert.songs.append(m_player->song(QStringLiteral("Desert Wind")));
    m_slow->pending.at(1).done(desert);
    QCOMPARE(m_search->state(), QStringLiteral("results"));
    QCOMPARE(m_search->songs()->trackAt(0).title, QStringLiteral("Desert Wind"));
    SearchHits night;
    night.songs.append(m_player->song(QStringLiteral("Night Drive")));
    m_slow->pending.at(0).done(night);
    QCOMPARE(m_search->songs()->count(), 1);
    QCOMPARE(m_search->songs()->trackAt(0).title, QStringLiteral("Desert Wind"));

    // A search still on its way when the box is cleared is dropped too.
    m_search->search(QStringLiteral("city"));
    m_search->search(QString());
    m_slow->pending.at(2).done(night);
    QCOMPARE(m_search->state(), QStringLiteral("landing"));
}

void SearchViewModelTest::clearingReturnsToTheLanding()
{
    type(QStringLiteral("night"));
    QVERIFY(m_search->songs()->count() > 0);
    QVERIFY(m_search->topSongs()->count() > 0);
    m_search->search(QStringLiteral("   "));
    QCOMPARE(m_search->state(), QStringLiteral("landing"));
    QCOMPARE(m_search->songs()->count(), 0);
    QCOMPARE(m_search->topSongs()->count(), 0);
    QCOMPARE(m_search->artists()->count(), 0);
    QCOMPARE(m_search->albums()->count(), 0);
    QVERIFY(m_search->topKind().isEmpty());

    type(QStringLiteral("night"));
    QCOMPARE(m_search->songs()->count(), 2);
}

void SearchViewModelTest::searchesAndWhatTheyLedToAreRemembered()
{
    m_search->search(QStringLiteral("night"));
    m_search->playSong(QStringLiteral("top"), 0);
    m_search->openCard(QStringLiteral("artists"), 0);
    const QList<SearchEntry> entries = m_recent->entries();
    QCOMPARE(entries.size(), 3);
    QCOMPARE(entries.at(0).page.title, QStringLiteral("Night Owls"));
    QCOMPARE(entries.at(1).kind, SearchEntry::Kind::Song);
    QCOMPARE(entries.at(2).words, QStringLiteral("night"));

    // Another source's results for the same words are no new search.
    m_recent->clear();
    m_search->reloadForSource();
    QCOMPARE(m_search->state(), QStringLiteral("results"));
    QVERIFY(m_recent->entries().isEmpty());
}

void SearchViewModelTest::resultsComeInTabs()
{
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("query"));
    QCOMPARE(search->tabs(), (QStringList{QStringLiteral("top"), QStringLiteral("songs"), QStringLiteral("artists"),
                                          QStringLiteral("albums")}));
    search->setTab(QStringLiteral("albums"));
    QCOMPARE(search->tab(), QStringLiteral("albums"));

    // No album was found: its tab goes, and the first one shows.
    OnlineResults results = withSongs({QStringLiteral("One")});
    results.found.playlists.append(online(ResourceType::Playlist, QStringLiteral("Mix")));
    m_online.answer(finished(results));
    QCOMPARE(search->tabs(), (QStringList{QStringLiteral("top"), QStringLiteral("songs"), QStringLiteral("playlists")}));
    QCOMPARE(search->tab(), QStringLiteral("top"));

    // Every search starts with the first.
    search->setTab(QStringLiteral("songs"));
    search->search(QStringLiteral("other"));
    m_online.answer(finished(results));
    QCOMPARE(search->tab(), QStringLiteral("top"));

    // With nothing else there is no Top.
    OnlineResults stations;
    stations.found.stations = {onlineSong(QStringLiteral("Jazz FM"))};
    m_online.answer(finished(stations));
    QCOMPARE(search->tabs(), QStringList{QStringLiteral("stations")});
    QCOMPARE(search->tab(), QStringLiteral("stations"));
}

void SearchViewModelTest::categoriesOpenGenresOrSearch()
{
    m_search->refreshLanding();
    lmp::ui::CollectionCardModel* tiles = m_search->categories();
    QCOMPARE(tiles->count(), SearchViewModel::CategoryTileCount);
    // The library's genres lead and open their pages; shortcuts search.
    QCOMPARE(tiles->cardAt(0).kind, QStringLiteral("genre"));
    m_search->openCategory(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("kind")), QStringLiteral("genre"));
    int shortcut = -1;
    for (int row = 0; row < tiles->count(); ++row) {
        if (tiles->cardAt(row).kind == QLatin1StringView("shortcut")) {
            shortcut = row;
            break;
        }
    }
    QVERIFY(shortcut >= 0);
    // A shortcut fills the rows with a picture that is not there yet.
    QSet<QString> objects;
    for (int row = 0; row < tiles->count(); ++row) {
        const lmp::ui::CollectionCardModel::Card tile = tiles->cardAt(row);
        QVERIFY2(tile.kind == QLatin1StringView("genre") || !objects.contains(tile.tileObject), qPrintable(tile.title));
        objects.insert(tile.tileObject);
    }
    m_search->openCategory(shortcut);
    QCOMPARE(m_search->query(), tiles->cardAt(shortcut).title);
}

void SearchViewModelTest::anAccountWithoutACatalogueShowsOnlyItsOwnGenres()
{
    Track song = m_player->song(QStringLiteral("Night Drive"));
    song.genre = QStringLiteral("Rock");
    bool hasCatalogue = false;
    SearchViewModel search(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        [song] { return lmp::core::home::HomeLibrary{.history = {song}}; }, nullptr, [&hasCatalogue] { return hasCatalogue; }});

    search.refreshLanding();
    QCOMPARE(search.categories()->count(), 1);
    search.openCategory(0);
    QCOMPARE(m_navigator->current().param(QStringLiteral("kind")), QStringLiteral("genre"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("key")), QStringLiteral("Rock"));

    hasCatalogue = true;
    search.refreshLanding();
    QCOMPARE(search.categories()->count(), SearchViewModel::CategoryTileCount);
    QCOMPARE(search.categories()->cardAt(0).kind, QStringLiteral("shortcut"));
}

void SearchViewModelTest::cardsOpenTheirPages()
{
    type(QStringLiteral("valleys"));
    QCOMPARE(m_search->albums()->count(), 1);
    m_search->openCard(QStringLiteral("albums"), 0);
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Collection);
    QCOMPARE(m_navigator->current().param(QStringLiteral("title")), QStringLiteral("Valleys"));
}

void SearchViewModelTest::providerSongsJoinLocalResults()
{
    Track remote = m_player->song(QStringLiteral("Night Remote"));
    remote.filePath.clear();
    remote.sourceKind = QStringLiteral("remote");
    remote.remoteId = QStringLiteral("tag-b:r1");
    remote.sourceUrl = QStringLiteral("https://music.example.test/r1");
    // A local song the provider also returns is listed once.
    const Track duplicate = m_player->song(QStringLiteral("Night Drive"));
    QList<QString> asked;
    SearchViewModel joined(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, nullptr, {}, {},
        [&asked, remote, duplicate](const QString& query) {
            asked.append(query);
            return QtFuture::makeReadyValueFuture(lmp::core::Result<QList<Track>>(QList<Track>{remote, duplicate}));
        }});
    joined.search(QStringLiteral("night"));
    QTRY_COMPARE_WITH_TIMEOUT(joined.songs()->count(), 3, 2000);
    QCOMPARE(asked, QList<QString>{QStringLiteral("night")});
    bool foundRemote = false;
    for (int row = 0; row < joined.songs()->count(); ++row) {
        foundRemote = foundRemote || joined.songs()->trackAt(row).title == QStringLiteral("Night Remote");
    }
    QVERIFY(foundRemote);
}

void SearchViewModelTest::melometaSongsFollowTheLibrarys()
{
    using lmp::test::FakeHttpTransport;
    const QTemporaryDir folder;
    QFile file(folder.filePath(QStringLiteral("songs.bin")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::packedSongList(
        {{QStringLiteral("Night Train"), QStringLiteral("Mira Sol"), QStringLiteral("Rails"), 900}}));
    file.close();
    FakeHttpTransport network;
    lmp::core::melometa::SongListStore list(file.fileName());
    lmp::core::melometa::MelometaClient client(
        {.musicBrainz = network, .listenBrainz = network, .wikimedia = network, .lrclib = network});
    lmp::core::melometa::MelometaSearch melometa(list, client, std::chrono::milliseconds(1));
    SearchViewModel search(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, nullptr, {}, {}, {}, &melometa, [] { return true; }});

    search.search(QStringLiteral("night"));
    QTRY_COMPARE(search.state(), QStringLiteral("results"));
    QStringList titles;
    for (int row = 0; row < search.songs()->count(); ++row) {
        titles.append(search.songs()->trackAt(row).title);
    }
    QCOMPARE(titles.constLast(), QStringLiteral("Night Train"));
    QVERIFY(titles.contains(QStringLiteral("Night Drive")));

    // Nothing found, and the services do not answer.
    search.search(QStringLiteral("zzzz"));
    QTRY_COMPARE(search.state(), QStringLiteral("searching"));
    const QStringList paths{QStringLiteral("/recording-search/json"), QStringLiteral("/ws/2/artist"),
                            QStringLiteral("/ws/2/release-group")};
    for (const QString& path : paths) {
        QTRY_VERIFY(network.waitingCount(path) > 0);
        while (network.waitingCount(path) > 0) {
            QVERIFY(network.answer(path, FakeHttpTransport::failed(lmp::core::FailureKind::Network)));
        }
    }
    QTRY_COMPARE(search.state(), QStringLiteral("error"));
}

std::unique_ptr<SearchViewModel> SearchViewModelTest::makeAddonSearch()
{
    return std::make_unique<SearchViewModel>(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, nullptr, {}, {}, {}, &m_online, [] { return true; }});
}

void SearchViewModelTest::aServersVideosAndPodcastsStandApart()
{
    using lmp::test::FakeHttpTransport;
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    FakePlaybackClock clock;
    lmp::core::catalog::CatalogClient client(m_modes->session.client);
    lmp::core::catalog::CatalogService service({client, m_modes->session.service, m_modes->accounts,
                                                m_modes->session.settings, clock, lmp::test::testTags()});
    SearchViewModel search(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, &service, [] { return true; }});
    m_modes->session.transport.script(
        QStringLiteral("/v1/music/search/all"),
        FakeHttpTransport::ok(
            R"({"songs":[],"videos":[{"id":"server:v1","provider":"server","title":"Live",)"
            R"("sourceUrl":"https://music.example.test/v1"}],)"
            R"("podcasts":[{"provider":"server","resourceType":"playlist","catalogId":"show-1","title":"Daily Talk"}]})"));
    search.search(QStringLiteral("live"));

    // They are results by themselves.
    QTRY_COMPARE(search.state(), QStringLiteral("results"));
    QCOMPARE(search.songs()->count(), 0);
    QCOMPARE(search.videos()->count(), 1);
    QCOMPARE(search.podcasts()->count(), 1);

    // The next search has none of them.
    m_modes->session.transport.script(QStringLiteral("/v1/music/search/all"), FakeHttpTransport::ok(R"({"songs":[]})"));
    search.search(QStringLiteral("nothing"));
    QTRY_COMPARE(search.state(), QStringLiteral("empty"));
    QCOMPARE(search.videos()->count(), 0);
}

void SearchViewModelTest::remixesAndUploadsHaveARow()
{
    using lmp::test::FakeHttpTransport;
    const QString path = QStringLiteral("/v1/music/search/all");
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    FakePlaybackClock clock;
    lmp::core::catalog::CatalogClient client(m_modes->session.client);
    lmp::core::catalog::CatalogService service({client, m_modes->session.service, m_modes->accounts,
                                                m_modes->session.settings, clock, lmp::test::testTags()});
    SearchViewModel search(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, &service, [] { return true; }});
    QStringList songs;
    for (int n = 1; n <= 12; ++n) {
        songs.append(QStringLiteral("{'id':'uploads:s%1','provider':'uploads','title':'Remix %1',"
                                    "'sourceUrl':'https://uploads.example.test/s%1'}").arg(n));
    }
    m_modes->session.transport.script(
        path, FakeHttpTransport::ok(lmp::test::json(
                  QStringLiteral("{'songs':[],'uploads':{'songs':[%1],"
                                 "'artists':[{'catalogId':'uploads-a1','name':'Maker','provider':'uploads'}]}}")
                      .arg(songs.join(QLatin1Char(',')))
                      .toUtf8()
                      .constData())));
    search.search(QStringLiteral("sky"));

    // A result by itself: the kind that leads.
    QTRY_COMPARE(search.state(), QStringLiteral("results"));
    QCOMPARE(search.uploads()->count(), 12);
    QVERIFY(search.hasOtherUploads());
    QVERIFY(m_menu->prepareCard(search.uploads(), 0));
    search.openAllUploads();
    QCOMPARE(m_navigator->current().kind(), Route::Kind::Uploads);
    QCOMPARE(m_navigator->current().param(QStringLiteral("query")), QStringLiteral("sky"));
    QCOMPARE(m_navigator->current().param(QStringLiteral("type")), QStringLiteral("song"));

    // An uploader's card opens their page and has no song menu.
    m_modes->session.transport.script(
        path, FakeHttpTransport::ok(R"({"songs":[],"uploads":{"artists":[{"catalogId":"uploads-a1","name":"Maker",)"
                                    R"("provider":"uploads"}]}})"));
    search.search(QStringLiteral("maker"));
    QTRY_COMPARE(search.uploads()->count(), 1);
    QVERIFY(!m_menu->prepareCard(search.uploads(), 0));
    search.openUpload(0);
    QVERIFY(m_navigator->current().kind() != Route::Kind::Uploads);

    // Nothing found: no row.
    m_modes->session.transport.script(path, FakeHttpTransport::ok(R"({"songs":[]})"));
    search.search(QStringLiteral("nothing"));
    QTRY_COMPARE(search.state(), QStringLiteral("empty"));
    QCOMPARE(search.uploads()->count(), 0);
}

// A card found online has the catalogue's menu, one of the library's the library's.
void SearchViewModelTest::cardsSayWhoseMenuTheyHave()
{
    QVERIFY(m_collections->createPlaylist(QStringLiteral("Night rides")));
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("night"));
    OnlineResults results = withSongs({QStringLiteral("Night Train")});
    results.found.playlists = {online(ResourceType::Playlist, QStringLiteral("Night time"))};
    m_online.answer(finished(results));
    QCOMPARE(search->playlists()->count(), 2);

    const QString playlists = QStringLiteral("playlists");
    QCOMPARE(search->onlineCard(playlists, 0), nullptr);
    lmp::ui::CatalogCardModel* card = search->onlineCard(playlists, 1);
    QVERIFY(card != nullptr);
    QCOMPARE(card->itemAt(0)->title, QStringLiteral("Night time"));
    QCOMPARE(search->onlineCard(playlists, 2), nullptr);

    QCOMPARE(search->topKind(), QStringLiteral("song"));
    QVERIFY(search->prepareTopSongMenu());
    QVERIFY(m_menu->menu()->rowCount() > 0);
    QCOMPARE(search->onlineTopCard(), nullptr);
}

void SearchViewModelTest::stationsJoinAServersSearch()
{
    using lmp::test::FakeHttpTransport;
    const QString path = QStringLiteral("/v1/music/search/all");
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    FakePlaybackClock clock;
    lmp::core::catalog::CatalogClient client(m_modes->session.client);
    lmp::core::catalog::CatalogService service({client, m_modes->session.service, m_modes->accounts,
                                                m_modes->session.settings, clock, lmp::test::testTags()});
    LateStations stations;
    bool isApart = true;
    SearchViewModel search(SearchViewModel::Parts{
        .source = *m_source,
        .groups = *m_groups,
        .actions = *m_actions,
        .player = *m_controller,
        .recent = *m_recent,
        .trackMenu = *m_menu,
        .navigator = *m_navigator,
        .catalog = &service,
        .online = [] { return true; },
        .broadcasts = &stations,
        .stationsApart = [&isApart] { return isApart; }});
    const auto searchFor = [&search](const QString& query) {
        search.search(query);
    };
    const auto serverFindsNothing = [this, &path] {
        FakeHttpTransport& network = m_modes->session.transport;
        QTRY_VERIFY(network.waitingCount(path) > 0);
        QVERIFY(network.answer(path, FakeHttpTransport::ok(R"({"songs":[]})")));
    };

    // After the server, which found nothing.
    searchFor(QStringLiteral("jazz"));
    serverFindsNothing();
    QTRY_COMPARE(search.state(), QStringLiteral("empty"));
    stations.answer(QStringLiteral("Jazz FM"));
    QTRY_COMPARE(search.state(), QStringLiteral("results"));
    QCOMPARE(search.stations()->trackAt(0).title, QStringLiteral("Jazz FM"));

    // Before it.
    searchFor(QStringLiteral("rock"));
    stations.answer(QStringLiteral("Rock FM"));
    serverFindsNothing();
    QTRY_COMPARE(search.stations()->trackAt(0).title, QStringLiteral("Rock FM"));
    QCOMPARE(search.state(), QStringLiteral("results"));

    // Never for a later search.
    searchFor(QStringLiteral("folk"));
    QPromise<LateStations::Stations> late = stations.takePending();
    isApart = false;
    searchFor(QStringLiteral("soul"));
    LateStations::answer(late, QStringLiteral("Folk FM"));
    serverFindsNothing();
    serverFindsNothing();
    QTRY_COMPARE(search.state(), QStringLiteral("empty"));
    QCOMPARE(search.stations()->count(), 0);
}

void SearchViewModelTest::theServicesSongsShowTheirLikes()
{
    using lmp::test::FakeHttpTransport;
    const QString path = QStringLiteral("/v1/music/search/all");
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    FakePlaybackClock clock;
    lmp::core::catalog::CatalogClient client(m_modes->session.client);
    lmp::core::catalog::CatalogService service({client, m_modes->session.service, m_modes->accounts,
                                                m_modes->session.settings, clock, lmp::test::testTags()});
    SearchViewModel search(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, &service, [] { return true; }});
    const QByteArray found = lmp::test::json(
        "{'songs':[{'resourceType':'song','id':'1','catalogId':'1','title':'Harbour','artistName':'Mira Sol',"
        "'sourceUrl':'https://music.example.test/1'}]}");
    const auto searchFor = [this, &search, &path, &found](const QString& query) {
        search.search(query);
        FakeHttpTransport& network = m_modes->session.transport;
        QTRY_VERIFY(network.waitingCount(path) > 0);
        QVERIFY(network.answer(path, FakeHttpTransport::ok(found)));
        QTRY_COMPARE(search.state(), QStringLiteral("results"));
    };
    searchFor(QStringLiteral("harbour"));
    QCOMPARE(search.songs()->count(), 1);
    const Track song = search.songs()->trackAt(0);
    const QString key = lmp::core::catalogSourceKey(song);
    QVERIFY(m_player->tracks.upsertLocalTrack(song, key).isOk());
    QVERIFY(m_player->tracks.setLiked(key, true));
    emit m_actions->likedChanged(key, true);
    QVERIFY(search.songs()->trackAt(0).liked);

    // Another order keeps the hearts.
    search.setSongSort(1);
    QVERIFY(search.songs()->trackAt(0).liked);
    search.setSongSort(0);

    searchFor(QStringLiteral("harbour lights"));
    QVERIFY(search.songs()->trackAt(0).liked);
    QVERIFY(search.topSongs()->trackAt(0).liked);
}

void SearchViewModelTest::podcastsJoinTheBuiltInServicesSearch()
{
    using lmp::test::FakeHttpTransport;
    const QString songsPath = QStringLiteral("/v1/music/search/all");
    const QString podcastsPath = QStringLiteral("/v1/music/podcasts/search");
    const auto podcasts = FakeHttpTransport::ok(R"({"shows":[{"id":"7","name":"Daily Talk"}]})");
    const auto noSongs = FakeHttpTransport::ok(R"({"songs":[]})");
    QVERIFY(m_modes->validate(QStringLiteral("owner-a")));
    FakePlaybackClock clock;
    lmp::core::catalog::CatalogClient client(m_modes->session.client);
    lmp::core::catalog::CatalogService service({client, m_modes->session.service, m_modes->accounts,
                                                m_modes->session.settings, clock, lmp::test::testTags()});
    SearchViewModel search(SearchViewModel::Parts{
        *m_source, *m_groups, *m_actions, *m_controller, *m_recent, *m_menu, *m_navigator,
        {}, &service, [] { return true; }});
    FakeHttpTransport& network = m_modes->session.transport;

    // After the songs, of which there are none.
    search.search(QStringLiteral("daily"));
    QTRY_VERIFY(network.waitingCount(songsPath) > 0);
    QVERIFY(network.answer(songsPath, noSongs));
    QTRY_COMPARE(search.state(), QStringLiteral("empty"));
    QVERIFY(network.answer(podcastsPath, podcasts));
    QTRY_COMPARE(search.state(), QStringLiteral("results"));
    QCOMPARE(search.podcasts()->count(), 1);

    // Before them.
    search.search(QStringLiteral("daily talk"));
    QTRY_VERIFY(network.waitingCount(podcastsPath) > 0);
    QVERIFY(network.answer(podcastsPath, podcasts));
    QVERIFY(network.answer(songsPath, noSongs));
    QTRY_COMPARE(search.podcasts()->count(), 1);
    QCOMPARE(search.state(), QStringLiteral("results"));
}

void SearchViewModelTest::theLastResultsStayUntilSomethingIsFound()
{
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("first"));
    QCOMPARE(search->state(), QStringLiteral("searching"));
    m_online.answer(finished(withSongs({QStringLiteral("One")})));
    QCOMPARE(search->state(), QStringLiteral("results"));
    QCOMPARE(search->topTitle(), QStringLiteral("One"));

    search->search(QStringLiteral("second"));
    m_online.answer({});
    QCOMPARE(search->state(), QStringLiteral("results"));
    QCOMPARE(search->topTitle(), QStringLiteral("One"));
    QVERIFY(!search->topPending());

    m_online.answer(finished(withSongs({QStringLiteral("Two")})));
    QCOMPARE(search->topTitle(), QStringLiteral("Two"));
    QCOMPARE(search->songs()->count(), 1);
    // Nothing is left to come and clear them.
    QTest::qWait(SearchViewModel::PatienceMs + 100);
    QCOMPARE(search->topTitle(), QStringLiteral("Two"));
}

void SearchViewModelTest::placeholdersFollowWhenNothingIsFoundForLong()
{
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("first"));
    m_online.answer(finished(withSongs({QStringLiteral("One")})));

    search->search(QStringLiteral("second"));
    QTRY_COMPARE_WITH_TIMEOUT(search->state(), QStringLiteral("searching"), 2 * SearchViewModel::PatienceMs);
    QCOMPARE(search->songs()->count(), 0);
    QCOMPARE(search->topKind(), QString());
    QVERIFY(search->topPending());
    QVERIFY(search->songsPending());
    QCOMPARE(search->artistsState(), QStringLiteral("loading"));
    QCOMPARE(search->albumsState(), QStringLiteral("loading"));

    m_online.answer(finished({}));
    QCOMPARE(search->state(), QStringLiteral("empty"));
    QVERIFY(!search->topPending());
}

void SearchViewModelTest::whatIsStillAskedForKeepsItsPlace()
{
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("query"));

    OnlineResults results = withSongs({QStringLiteral("One")});
    m_online.answer(results);
    QCOMPARE(search->state(), QStringLiteral("results"));
    QVERIFY(search->topPending());
    QVERIFY(search->songsPending());
    QCOMPARE(search->artistsState(), QStringLiteral("loading"));

    results.songs = Progress::Done;
    results.artists = Progress::Done;
    results.found.artists.append(online(ResourceType::Artist, QStringLiteral("Somebody")));
    m_online.answer(results);
    QVERIFY(!search->songsPending());
    QCOMPARE(search->artistsState(), QString());
    QCOMPARE(search->artists()->count(), 1);
    QCOMPARE(search->albumsState(), QStringLiteral("loading"));

    results.albums = Progress::Failed;
    m_online.answer(results);
    QCOMPARE(search->albumsState(), QStringLiteral("failed"));
    QVERIFY(!search->topPending());
    QCOMPARE(search->topTitle(), QStringLiteral("One"));
}

void SearchViewModelTest::theTopResultStaysOnceShown()
{
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("query"));

    OnlineResults results = withSongs({QStringLiteral("One")});
    results.found.artists.append(online(ResourceType::Artist, QStringLiteral("Somebody")));
    results.found.topKind = QStringLiteral("artist");
    results.found.topItem = results.found.artists.constFirst();
    m_online.answer(results);
    QCOMPARE(search->topTitle(), QStringLiteral("Somebody"));
    QVERIFY(!search->topPending());

    results.found.albums.append(online(ResourceType::Album, QStringLiteral("query")));
    results.found.topKind = QStringLiteral("album");
    results.found.topItem = results.found.albums.constFirst();
    m_online.answer(finished(results));
    QCOMPARE(search->topKind(), QStringLiteral("artist"));
    QCOMPARE(search->topTitle(), QStringLiteral("Somebody"));

    // The next search has one of its own.
    search->search(QStringLiteral("other"));
    m_online.answer(finished(results));
    QCOMPARE(search->topKind(), QStringLiteral("album"));
}

void SearchViewModelTest::ownPlaylistsComeWithTheFoundOnes()
{
    QVERIFY(m_collections->createPlaylist(QStringLiteral("Night rides")));
    const std::unique_ptr<SearchViewModel> search = makeAddonSearch();
    search->search(QStringLiteral("night"));
    // Not before the others: they would move aside for them.
    QCOMPARE(search->playlists()->count(), 0);

    OnlineResults results = withSongs({QStringLiteral("One")});
    results.found.playlists.append(online(ResourceType::Playlist, QStringLiteral("Night time")));
    m_online.answer(results);
    QCOMPARE(search->playlists()->count(), 2);
    QCOMPARE(search->playlists()->cardAt(0).title, QStringLiteral("Night rides"));

    const QSignalSpy resets(search->playlists(), &QAbstractItemModel::modelReset);
    m_online.answer(finished(results));
    QCOMPARE(search->playlists()->count(), 2);
    QCOMPARE(resets.count(), 0);
}

QTEST_MAIN(SearchViewModelTest)
#include "tst_search_view_model.moc"
