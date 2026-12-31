#include <QFuture>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTest>
#include <QUrl>

#include <optional>

#include "CatalogFixtures.h"
#include "FakePlaybackClock.h"
#include "ModeServiceFixture.h"
#include "core/account/AccountServer.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/catalog/ArtistPageLoader.h"
#include "core/catalog/CatalogClient.h"
#include "core/catalog/CatalogService.h"
#include "core/settings/SettingKeys.h"

namespace catalog = lmp::core::catalog;
using catalog::ChartKind;
using catalog::ChartRef;
using catalog::ResourceType;
using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::test::FakeHttpTransport;
using lmp::test::json;
using lmp::test::testTags;

namespace {

const QString kOwner = QStringLiteral("owner-a");
const QString kDiscoveryPath = QStringLiteral("/v1/music/catalog/discovery");
const QString kChartsPath = QStringLiteral("/v1/music/catalog/charts");
const QString kPodcastsPath = QStringLiteral("/v1/music/podcasts");
const QString kStationsPath = QStringLiteral("/v1/music/stations");
const QString kSearchPath = QStringLiteral("/v1/music/search/all");
const QString kArtistPath = QStringLiteral("/v1/music/catalog/artists/detail");
const QString kSongAlbumPath = QStringLiteral("/v1/music/catalog/songs/album");
const QString kResolvePath = QStringLiteral("/v1/music/catalog/artists/resolve");

QByteArray discoveryAnswer(const char* title)
{
    return json((std::string("{'storefront':'in','shelves':[{'id':'s','title':'") + title
                 + "','resourceType':'album','items':[{'catalogId':'a1','resourceType':'album','name':'A'}]}],"
                   "'charts':[{'kind':'global','id':'top-songs','name':'India','title':'Top Songs in India',"
                   "'resourceType':'song'}]}")
                    .c_str());
}

struct ServiceFixture {
    ServiceFixture()
        : client(modes.session.client, [this] { return country; })
        , service({client, modes.session.service, modes.accounts, modes.session.settings, clock, testTags()})
    {
    }

    template <typename T>
    std::optional<T> outcome(QFuture<T> future)
    {
        return lmp::test::ModeServiceFixture::outcomeOf(std::move(future));
    }

    QString lastQuery(const QString& path) const
    {
        for (qsizetype index = transport().requests.size() - 1; index >= 0; --index) {
            const QUrl url = transport().requests.at(index).url;
            if (url.path() == path) {
                return url.query(QUrl::FullyEncoded);
            }
        }
        return QStringLiteral("<none>");
    }

    // Signed in to a server the user chose.
    [[nodiscard]] bool signInTo(const QStringList& features)
    {
        lmp::core::account::AccountServer server;
        server.origin = QStringLiteral("http://192.168.1.20:4810");
        server.name = QStringLiteral("Home Media");
        server.passwordSignIn = true;
        server.features = features;
        modes.session.client.setServer(server);

        modes.session.storeSession(QStringLiteral("bearer-x"));
        transport().script(lmp::test::kProfilePath, lmp::test::AccountSessionFixture::profileAnswer(kOwner));
        modes.session.service.restore();
        return modes.waitForSession(lmp::core::account::AccountSessionState::Validated);
    }

    FakeHttpTransport& transport() { return modes.session.transport; }
    const FakeHttpTransport& transport() const { return modes.session.transport; }

    // Picked in this app.
    QString country = QStringLiteral("us");
    lmp::test::ModeServiceFixture modes;
    FakePlaybackClock clock;
    catalog::CatalogClient client;
    catalog::CatalogService service;
};

} // namespace

class CatalogServiceTest : public QObject {
    Q_OBJECT

private slots:
    void requestsAreBuilt();
    void albumsLikeOneAreAskedByItsIdentity();
    void suggestionsAreAskedForThePickedCountry();
    void needsASession();
    void aFreshCopyIsReused();
    void aStaleCopyShowsWhileItRefreshes();
    void anExpiredCopyIsShownOnlyWhenLoadingFails();
    void onlyTheLatestUsedCopiesAreKept();
    void forceSkipsTheCopy();
    void requestsShareOneLoad();
    void everyCallerOfASharedLoadHearsBack();
    void aRegionChangeClearsTheCache();
    void aServerAnswersForThePickedCountry();
    void aServerHasPodcastsStationsAndMoods();
    void theBuiltInServiceHasItsOwnPodcastsAndStations();
    void aPodcastComesInParts();
    void decadesAndCountriesHavePages();
    void discoveryIsKeptForTheNextLaunch();
    void aGlobalChartUsesTheDescriptorDiscoveryHolds();
    void anArtistMissIsRememberedForFiveMinutes();
    void theLastSearchsUploadsAreReused();
    void anUploadersPageOpensByItsIdAlone();
    void anArtistThePlanLeavesOutOpensByName();
    void aSongsOwnAlbumIsUsedWhereItMust();
};

void CatalogServiceTest::requestsAreBuilt()
{
    ServiceFixture fixture;
    const QString bearer = QStringLiteral("bearer-x");
    (void)fixture.client.discovery(bearer, QStringLiteral("IN"));
    QCOMPARE(fixture.lastQuery(kDiscoveryPath), QStringLiteral("storefront=in&includeCityChartGroups=true"));

    (void)fixture.client.chart(bearer, {QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-albums"), ResourceType::Album},
                               10, 25);
    QCOMPARE(fixture.lastQuery(kChartsPath), QStringLiteral("storefront=in&type=albums&limit=25&offset=10"));
    (void)fixture.client.chart(bearer, {QStringLiteral("gb"), ChartKind::City, QStringLiteral("city-london"), ResourceType::Song},
                               0, 50);
    QCOMPARE(fixture.lastQuery(kChartsPath), QStringLiteral("storefront=gb&type=songs&limit=50&cityId=city-london"));
    // The limit is held to 100 and an offset below 1 is left out.
    (void)fixture.client.chart(bearer, {QStringLiteral("in"), ChartKind::Genre, QStringLiteral("14"), ResourceType::Song}, -3,
                               500);
    QCOMPARE(fixture.lastQuery(kChartsPath), QStringLiteral("storefront=in&type=songs&limit=100&genreId=14"));

    (void)fixture.client.detail(bearer, QStringLiteral("in"), ResourceType::Playlist, QStringLiteral("pl.a/b"));
    QCOMPARE(fixture.transport().requests.last().url.path(QUrl::FullyEncoded),
             QStringLiteral("/v1/music/catalog/playlists/pl.a%2Fb"));

    (void)fixture.client.catalogArtistSection(bearer, QStringLiteral("in"), QStringLiteral("42"),
                                              catalog::ArtistSection::Albums, 50, 50);
    QCOMPARE(fixture.transport().requests.last().url.toString(QUrl::FullyEncoded).section(QLatin1Char('/'), 3),
             QStringLiteral("v1/music/catalog/artists/42/view/full-albums?storefront=in&limit=50&offset=50"));

    (void)fixture.client.providerAlbum(bearer, {{}, {}, QStringLiteral("Some & Album"), QStringLiteral("tag-b")},
                                       QStringLiteral("Band"));
    QCOMPARE(fixture.lastQuery(QStringLiteral("/v1/music/catalog/albums/detail")),
             QStringLiteral("name=Some%20%26%20Album&artist=Band"));

    (void)fixture.client.newReleases(bearer, QStringLiteral("in"), catalog::NewReleasesKind::Songs, 20);
    QCOMPARE(fixture.lastQuery(QStringLiteral("/v1/music/catalog/new-releases")),
             QStringLiteral("storefront=in&kind=songs&offset=20&limit=20"));
    (void)fixture.client.searchAll(bearer, QStringLiteral(" a+b "), testTags());
    QCOMPARE(fixture.lastQuery(kSearchPath), QStringLiteral("q=a%2Bb&sources=uploads,planned"));
    // A build without the private lists asks as it always did.
    (void)fixture.client.searchAll(bearer, QStringLiteral(" a+b "), catalog::SourceTags{});
    QCOMPARE(fixture.lastQuery(kSearchPath), QStringLiteral("q=a%2Bb"));

    // Invalid input sends nothing.
    const qsizetype sent = fixture.transport().requests.size();
    QCOMPARE(fixture.outcome(fixture.client.discovery(bearer, QStringLiteral("india")))->failure().kind, FailureKind::Unknown);
    (void)fixture.client.chart(bearer, {QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-hits"), ResourceType::Song},
                               0, 10);
    (void)fixture.client.providerArtist(bearer, {});
    (void)fixture.client.externalPlaylist(bearer, QStringLiteral("XPshort"), testTags());
    (void)fixture.client.search(bearer, QStringLiteral("   "));
    QCOMPARE(fixture.transport().requests.size(), sent);
}

void CatalogServiceTest::albumsLikeOneAreAskedByItsIdentity()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    const QString path = QStringLiteral("/v1/music/catalog/albums/more");
    const auto answer = FakeHttpTransport::ok(json(
        "{'relatedAlbums':["
        "{'resourceType':'album','provider':'tag-a','catalogId':'42','title':'Slow Tide','artistName':'Mara Quill'},"
        "{'resourceType':'album','provider':'tag-a','title':'No id'}],'otherVersions':[],'appearsOn':[]}"));

    fixture.transport().script(path, answer);
    const auto byId = fixture.outcome(fixture.service.relatedAlbums({QStringLiteral("7"), {}, {}, {}}, {}));
    QVERIFY(byId && *byId);
    QCOMPARE(byId->value().size(), 1);
    QCOMPARE(byId->value().constFirst().title, QStringLiteral("Slow Tide"));
    QCOMPARE(byId->value().constFirst().subtitle, QStringLiteral("Mara Quill"));
    QVERIFY(fixture.lastQuery(path).startsWith(QStringLiteral("catalogId=7&storefront=")));

    fixture.transport().script(path, answer);
    (void)fixture.outcome(
        fixture.service.relatedAlbums({{}, {}, QStringLiteral("Evening Pier"), {}}, QStringLiteral("Ivo Senn")));
    QVERIFY(fixture.lastQuery(path).startsWith(
        QStringLiteral("name=Evening%20Pier&artist=Ivo%20Senn&storefront=")));

    // A service without this address reads "more" as an album's id.
    fixture.transport().script(path, FakeHttpTransport::ok(json("{'album':{}}")));
    const auto unknown = fixture.outcome(fixture.service.relatedAlbums({QStringLiteral("8"), {}, {}, {}}, {}));
    QVERIFY(unknown && !*unknown);
}

void CatalogServiceTest::suggestionsAreAskedForThePickedCountry()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    const QString path = QStringLiteral("/v1/music/catalog/suggestions");
    fixture.transport().script(
        path, FakeHttpTransport::ok(json("{'suggestions':[{'kind':'terms','searchTerm':'night drive'}]}")));

    const auto answer = fixture.outcome(fixture.service.suggestions(QStringLiteral(" nig ")));
    QVERIFY(answer && *answer);
    QCOMPARE(answer->value().searches.constFirst().words, QStringLiteral("night drive"));
    const QString query = fixture.lastQuery(path);
    QVERIFY(query.startsWith(QStringLiteral("storefront=")));
    QVERIFY(query.endsWith(QStringLiteral("&limit=10&q=nig")));
}

void CatalogServiceTest::needsASession()
{
    ServiceFixture fixture;
    const std::optional<Result<catalog::Discovery>> result = fixture.outcome(fixture.service.discovery());
    QVERIFY(result && !result->isOk());
    QCOMPARE(result->failure().kind, FailureKind::Unauthorized);
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 0);
}

void CatalogServiceTest::aFreshCopyIsReused()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("First")));
    std::optional<Result<catalog::Discovery>> first = fixture.outcome(fixture.service.discovery());
    QVERIFY(first && first->isOk());
    QCOMPARE(first->value().shelves.at(0).title, QStringLiteral("First"));
    fixture.clock.advance(60'000);
    const std::optional<Result<catalog::Discovery>> again = fixture.outcome(fixture.service.discovery());
    QCOMPARE(again->value().shelves.at(0).title, QStringLiteral("First"));
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 1);
}

void CatalogServiceTest::aStaleCopyShowsWhileItRefreshes()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("First")));
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    QSignalSpy refreshed(&fixture.service, &catalog::CatalogService::refreshed);
    fixture.clock.advance(3 * 60'000);
    // Shown at once from the copy, while a fresh one loads.
    const std::optional<Result<catalog::Discovery>> shown = fixture.outcome(fixture.service.discovery());
    QCOMPARE(shown->value().shelves.at(0).title, QStringLiteral("First"));
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 2);
    // A second visit while it loads starts no other refresh.
    (void)fixture.service.discovery();
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 2);
    QVERIFY(fixture.transport().answer(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Second"))));
    QTRY_COMPARE(refreshed.count(), 1);
    QCOMPARE(refreshed.at(0).at(0).toString(), catalog::discoveryKey(QStringLiteral("in")));
    QCOMPARE(fixture.outcome(fixture.service.discovery())->value().shelves.at(0).title, QStringLiteral("Second"));
}

void CatalogServiceTest::anExpiredCopyIsShownOnlyWhenLoadingFails()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    const QString path = QStringLiteral("/v1/music/catalog/storefronts");
    fixture.transport().script(path, FakeHttpTransport::ok(json("{'storefronts':[{'code':'in','name':'India'}]}")));
    QCOMPARE(fixture.outcome(fixture.service.regions())->value().size(), 1);
    fixture.clock.advance(8ULL * 24 * 60 * 60 * 1000);
    fixture.transport().script(path, FakeHttpTransport::failed(FailureKind::Network));
    const std::optional<Result<QList<catalog::Region>>> offline = fixture.outcome(fixture.service.regions());
    QVERIFY(offline && offline->isOk());
    QCOMPARE(offline->value().at(0).name, QStringLiteral("India"));
    QCOMPARE(fixture.transport().requestCount(path), 2);
    fixture.transport().script(path, FakeHttpTransport::ok(json("{'storefronts':[{'code':'gb','name':'UK'}]}")));
    QCOMPARE(fixture.outcome(fixture.service.regions())->value().at(0).code, QStringLiteral("gb"));
}

void CatalogServiceTest::onlyTheLatestUsedCopiesAreKept()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("First")));
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    const auto open = [&fixture](int number) {
        fixture.transport().script(
            kResolvePath, FakeHttpTransport::ok(json("{'artist':{'catalogId':'7','resourceType':'artist','name':'A'}}")));
        return fixture.outcome(fixture.service.resolveArtist(QStringLiteral("Artist %1").arg(number)))->isOk();
    };
    for (int number = 0; number < catalog::CatalogMaxCopies; ++number) {
        QVERIFY(open(number));
        // The first stays in use.
        QVERIFY(open(0));
    }
    const int asked = fixture.transport().requestCount(kResolvePath);
    QCOMPARE(asked, catalog::CatalogMaxCopies);

    // One more pushes out the one unused the longest, and Home stays.
    QVERIFY(open(catalog::CatalogMaxCopies));
    QVERIFY(open(0));
    QVERIFY(open(2));
    QCOMPARE(fixture.transport().requestCount(kResolvePath), asked + 1);
    QVERIFY(open(1));
    QCOMPARE(fixture.transport().requestCount(kResolvePath), asked + 2);
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 1);
}

void CatalogServiceTest::forceSkipsTheCopy()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("First")));
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Forced")));
    QCOMPARE(fixture.outcome(fixture.service.discovery(true))->value().shelves.at(0).title, QStringLiteral("Forced"));
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 2);
}

void CatalogServiceTest::everyCallerOfASharedLoadHearsBack()
{
    // A QFuture keeps one continuation: two pages asking at once must both
    // hear the answer, not only the last to ask.
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    int heard = 0;
    QObject context;
    (void)fixture.service.discovery().then(&context, [&heard](const Result<catalog::Discovery>& answer) {
        heard += answer ? 1 : 0;
    });
    (void)fixture.service.discovery().then(&context, [&heard](const Result<catalog::Discovery>& answer) {
        heard += answer ? 1 : 0;
    });
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 1);
    QVERIFY(fixture.transport().answer(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Shared"))));
    QTRY_COMPARE(heard, 2);
}

void CatalogServiceTest::requestsShareOneLoad()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    QFuture<Result<catalog::Discovery>> first = fixture.service.discovery();
    QFuture<Result<catalog::Discovery>> second = fixture.service.discovery();
    QCOMPARE(fixture.transport().requestCount(kDiscoveryPath), 1);
    QVERIFY(fixture.transport().answer(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Shared"))));
    QCOMPARE(fixture.outcome(first)->value().shelves.at(0).title, QStringLiteral("Shared"));
    QCOMPARE(fixture.outcome(second)->value().shelves.at(0).title, QStringLiteral("Shared"));

    // A forced load replaces one under way; the older answer is not kept.
    fixture.clock.advance(3 * 60'000);
    const QString path = QStringLiteral("/v1/music/catalog/storefronts");
    QFuture<Result<QList<catalog::Region>>> older = fixture.service.regions();
    QFuture<Result<QList<catalog::Region>>> newer = fixture.service.regions(true);
    QVERIFY(fixture.transport().answer(path, FakeHttpTransport::ok(json("{'storefronts':[{'code':'aa'}]}"))));
    QVERIFY(fixture.transport().answer(path, FakeHttpTransport::ok(json("{'storefronts':[{'code':'bb'}]}"))));
    QVERIFY(fixture.outcome(older));
    QVERIFY(fixture.outcome(newer));
    QCOMPARE(fixture.outcome(fixture.service.regions())->value().at(0).code, QStringLiteral("bb"));
}

void CatalogServiceTest::aRegionChangeClearsTheCache()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    QSignalSpy cleared(&fixture.service, &catalog::CatalogService::cleared);
    QFuture<Result<catalog::Discovery>> pending = fixture.service.discovery();
    const std::uint64_t generation = fixture.service.generation();
    fixture.modes.session.settings.setString(lmp::core::settings::keys::CatalogStorefront, QStringLiteral("gb"));
    QCOMPARE(cleared.count(), 1);
    QVERIFY(fixture.service.generation() > generation);
    QCOMPARE(fixture.service.region(), QStringLiteral("gb"));
    // The answer for the old region arrives after the change: not kept.
    QVERIFY(fixture.transport().answer(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Old"))));
    QCOMPARE(fixture.outcome(pending)->failure().kind, FailureKind::Cancelled);
    (void)fixture.service.discovery();
    QCOMPARE(fixture.lastQuery(kDiscoveryPath), QStringLiteral("storefront=gb&includeCityChartGroups=true"));
    // Setting the same region again changes nothing.
    fixture.modes.session.settings.setString(lmp::core::settings::keys::CatalogStorefront, QStringLiteral("GB"));
    QCOMPARE(cleared.count(), 1);
}

void CatalogServiceTest::aServerAnswersForThePickedCountry()
{
    ServiceFixture fixture;
    QVERIFY(fixture.signInTo({QStringLiteral("catalog"), QStringLiteral("countries"), QStringLiteral("search-groups")}));
    fixture.service.followScope();
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Of the US")));
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    QCOMPARE(fixture.lastQuery(kDiscoveryPath), QStringLiteral("storefront=in&includeCityChartGroups=true&country=us"));

    // Another country: nothing of the last one shows, not even at the next launch.
    QSignalSpy cleared(&fixture.service, &catalog::CatalogService::cleared);
    fixture.country.clear();
    fixture.service.followScope();
    QCOMPARE(cleared.count(), 1);
    QVERIFY(!fixture.service.storedDiscovery());
    (void)fixture.service.discovery();
    QVERIFY(fixture.lastQuery(kDiscoveryPath).endsWith(QStringLiteral("&country=world")));
    fixture.service.followScope();
    QCOMPARE(cleared.count(), 1);
    fixture.country = QStringLiteral("us");
    QCOMPARE(fixture.service.storedDiscovery()->shelves.at(0).title, QStringLiteral("Of the US"));

    (void)fixture.client.searchAll(QStringLiteral("bearer-x"), QStringLiteral("sky"), testTags());
    QCOMPARE(fixture.lastQuery(kSearchPath),
             QStringLiteral("q=sky&apart=videos,podcasts,stations&country=us"));
}

void CatalogServiceTest::aServerHasPodcastsStationsAndMoods()
{
    ServiceFixture fixture;
    QVERIFY(fixture.signInTo({QStringLiteral("podcasts"), QStringLiteral("stations"), QStringLiteral("countries")}));

    // Each for the country it is asked for, not the picked one.
    fixture.transport().script(kPodcastsPath, FakeHttpTransport::ok(json(
        "{'podcasts':[{'resourceType':'playlist','provider':'server','catalogId':'show-1','title':'Daily Talk'}]}")));
    const auto podcasts = fixture.outcome(fixture.service.popularPodcasts(QStringLiteral("in"), {}));
    QCOMPARE(podcasts->value().podcasts.at(0).catalogId, QStringLiteral("show-1"));
    QCOMPARE(fixture.lastQuery(kPodcastsPath), QStringLiteral("country=in"));

    // A server sends every episode at once, in the way of its lists.
    fixture.transport().script(QStringLiteral("/v1/music/catalog/playlists/show-1"), FakeHttpTransport::ok(json(
        "{'playlist':{'resourceType':'playlist','provider':'server','catalogId':'show-1','title':'Daily Talk'}}")));
    const auto target = podcasts->value().podcasts.at(0).collectionTarget;
    const auto page = fixture.outcome(fixture.service.podcastEpisodes(*target, 0, 50));
    QCOMPARE(page->value().item.title, QStringLiteral("Daily Talk"));
    QCOMPARE(page->value().item.collectionTarget, target);
    QVERIFY(!page->value().nextOffset);

    const QByteArray station = json(
        "{'stations':[{'id':'server:r1','provider':'server','title':'Radio One','sourceUrl':'https://music.example.test/r1'}]}");
    fixture.transport().script(kStationsPath, FakeHttpTransport::ok(station));
    QCOMPARE(fixture.outcome(fixture.service.popularStations({}))->value().at(0).title, QStringLiteral("Radio One"));
    QCOMPARE(fixture.lastQuery(kStationsPath), QStringLiteral("country=world"));
    fixture.transport().script(kStationsPath, FakeHttpTransport::ok(station));
    QVERIFY(fixture.outcome(fixture.service.stationsNamed(QStringLiteral(" one ")))->isOk());
    QCOMPARE(fixture.lastQuery(kStationsPath), QStringLiteral("q=one"));

    fixture.transport().script(QStringLiteral("/v1/music/catalog/moods/calm"), FakeHttpTransport::ok(json(
        "{'title':'Calm','playlists':[{'resourceType':'playlist','catalogId':'list-1','title':'Slow evening'}]}")));
    const auto mood = fixture.outcome(fixture.service.moodPlaylists(QStringLiteral("calm")));
    QCOMPARE(mood->value().title, QStringLiteral("Calm"));
    QCOMPARE(mood->value().items.at(0).title, QStringLiteral("Slow evening"));
    QVERIFY(fixture.lastQuery(QStringLiteral("/v1/music/catalog/moods/calm"))
                .startsWith(QStringLiteral("storefront=")));

    // Something else than such a list is a failure, not an empty page.
    fixture.transport().script(kStationsPath, FakeHttpTransport::ok("{}"));
    QCOMPARE(fixture.outcome(fixture.service.popularStations(QStringLiteral("de")))->failure().kind,
             FailureKind::InvalidResponse);
}

void CatalogServiceTest::theBuiltInServiceHasItsOwnPodcastsAndStations()
{
    const QString popularPath = QStringLiteral("/v1/music/podcasts/popular");
    const QString podcastSearchPath = QStringLiteral("/v1/music/podcasts/search");
    const QString stationSearchPath = QStringLiteral("/v1/music/stations/search");
    const QByteArray podcasts = json("{'shows':[{'id':'7','name':'Daily Talk'}]}");
    const QByteArray stations = json("{'stations':[{'id':'11111111-2222-4333-8444-555555555551','name':'Radio One'}]}");
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));

    fixture.transport().script(popularPath, FakeHttpTransport::ok(podcasts));
    QCOMPARE(fixture.outcome(fixture.service.popularPodcasts(QStringLiteral("gb"), {}))->value().podcasts.at(0).title,
             QStringLiteral("Daily Talk"));
    QCOMPARE(fixture.lastQuery(popularPath), QStringLiteral("country=gb"));
    // Podcasts are popular in a country, never in the whole world.
    fixture.transport().script(popularPath, FakeHttpTransport::ok(podcasts));
    QVERIFY(fixture.outcome(fixture.service.popularPodcasts({}, {}))->isOk());
    QCOMPARE(fixture.lastQuery(popularPath), QStringLiteral("country=") + fixture.service.region());
    fixture.transport().script(podcastSearchPath, FakeHttpTransport::ok(podcasts));
    QVERIFY(fixture.outcome(fixture.service.podcastsNamed(QStringLiteral(" day & night ")))->isOk());
    QCOMPARE(fixture.lastQuery(podcastSearchPath),
             QStringLiteral("q=day%20%26%20night&country=") + fixture.service.region());

    fixture.transport().script(kStationsPath, FakeHttpTransport::ok(stations));
    QCOMPARE(fixture.outcome(fixture.service.popularStations({}))->value().at(0).title, QStringLiteral("Radio One"));
    QCOMPARE(fixture.lastQuery(kStationsPath), QStringLiteral("country=world"));
    fixture.transport().script(stationSearchPath, FakeHttpTransport::ok(stations));
    QVERIFY(fixture.outcome(fixture.service.stationsNamed(QStringLiteral("one")))->isOk());
    QCOMPARE(fixture.lastQuery(stationSearchPath), QStringLiteral("q=one"));

    // A chosen server finds podcasts in its search for everything.
    ServiceFixture chosen;
    QVERIFY(chosen.signInTo({QStringLiteral("podcasts")}));
    chosen.transport().script(QStringLiteral("/v1/music/search/all"), FakeHttpTransport::ok(json("{}")));
    QVERIFY(chosen.outcome(chosen.service.podcastsNamed(QStringLiteral("day")))->value().isEmpty());
    QCOMPARE(chosen.lastQuery(podcastSearchPath), QStringLiteral("<none>"));
}

void CatalogServiceTest::aPodcastComesInParts()
{
    const QString path = QStringLiteral("/v1/music/podcasts/shows/7");
    const auto part = [](const char* episode, const char* nextOffset) {
        return json((std::string("{'show':{'id':'7','name':'Daily Talk','episodeCount':101},'episodes':[{'id':'7-")
                     + episode + "','title':'Episode " + episode + "'}],'nextOffset':" + nextOffset + "}")
                        .c_str());
    };
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    const auto podcast = lmp::core::addon::addonPageIdentity(
        {QStringLiteral("account"), lmp::core::addon::AddonItemKind::Podcast, QStringLiteral("7")},
        QStringLiteral("Daily Talk"));

    fixture.transport().script(path, FakeHttpTransport::ok(part("a", "50")));
    const auto page = fixture.outcome(fixture.service.providerAlbum(podcast, {}));
    QCOMPARE(page->value().tracks.constFirst().title, QStringLiteral("Episode a"));
    QCOMPARE(page->value().nextOffset, 50);
    QCOMPARE(fixture.lastQuery(path), QStringLiteral("offset=0&limit=50"));

    fixture.transport().script(path, FakeHttpTransport::ok(part("b", "null")));
    const auto more = fixture.outcome(fixture.service.podcastEpisodes(podcast, 50, 50));
    QCOMPARE(more->value().tracks.constFirst().title, QStringLiteral("Episode b"));
    QVERIFY(!more->value().nextOffset);
    QCOMPARE(fixture.lastQuery(path), QStringLiteral("offset=50&limit=50"));
}

void CatalogServiceTest::decadesAndCountriesHavePages()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));

    const QString decadePath = QStringLiteral("/v1/music/catalog/decades/1980");
    fixture.transport().script(decadePath, FakeHttpTransport::ok(json(
        "{'title':'1980s','items':[{'resourceType':'playlist','catalogId':'list-1','title':'Synth years'}]}")));
    const auto decade = fixture.outcome(fixture.service.decadePlaylists(QStringLiteral("1980")));
    QCOMPARE(decade->value().title, QStringLiteral("1980s"));
    QCOMPARE(decade->value().items.at(0).title, QStringLiteral("Synth years"));
    QVERIFY(fixture.lastQuery(decadePath).startsWith(QStringLiteral("storefront=")));

    fixture.transport().script(QStringLiteral("/v1/music/catalog/world"), FakeHttpTransport::ok(json(
        "{'items':[{'country':'br','artists':[{'provider':'tag-b','catalogId':'a','name':'Some Singer'}]}]}")));
    QCOMPARE(fixture.outcome(fixture.service.countries())->value().at(0).code, QStringLiteral("br"));

    fixture.transport().script(QStringLiteral("/v1/music/catalog/world/br"), FakeHttpTransport::ok(json(
        "{'popularArtistsShelf':{'items':[{'provider':'tag-b','catalogId':'a','name':'Some Singer'}]}}")));
    QCOMPARE(fixture.outcome(fixture.service.countryMusic(QStringLiteral("br")))->value().popular.artists.size(), 1);
    QVERIFY(!fixture.outcome(fixture.service.countryMusic(QStringLiteral("nowhere")))->isOk());
}

void CatalogServiceTest::discoveryIsKeptForTheNextLaunch()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    QVERIFY(!fixture.service.storedDiscovery());
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Saved")));
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    const std::optional<catalog::Discovery> stored = fixture.service.storedDiscovery();
    QVERIFY(stored);
    QCOMPARE(stored->shelves.at(0).title, QStringLiteral("Saved"));
    // An empty page is not kept over a useful one.
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(json("{'storefront':'in','shelves':[]}")));
    QVERIFY(fixture.outcome(fixture.service.discovery(true))->isOk());
    QCOMPARE(fixture.service.storedDiscovery()->shelves.at(0).title, QStringLiteral("Saved"));
}

void CatalogServiceTest::aGlobalChartUsesTheDescriptorDiscoveryHolds()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kDiscoveryPath, FakeHttpTransport::ok(discoveryAnswer("Home")));
    QVERIFY(fixture.outcome(fixture.service.discovery())->isOk());
    const ChartRef topSongs{QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-songs"), ResourceType::Song};
    fixture.transport().script(kChartsPath, FakeHttpTransport::ok(json("{'storefront':'in','items':[]}")));
    const std::optional<Result<catalog::Chart>> chart = fixture.outcome(fixture.service.chart(topSongs));
    QVERIFY(chart && chart->isOk());
    QCOMPARE(chart->value().descriptor.name, QStringLiteral("India"));
    QCOMPARE(fixture.lastQuery(kChartsPath), QStringLiteral("storefront=in&type=songs&limit=100"));
}

void CatalogServiceTest::anArtistMissIsRememberedForFiveMinutes()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kResolvePath, FakeHttpTransport::ok(json("{}")));
    std::optional<Result<std::optional<catalog::CatalogItem>>> miss =
        fixture.outcome(fixture.service.resolveArtist(QStringLiteral("Nobody")));
    QVERIFY(miss && miss->isOk() && !miss->value());
    QVERIFY(!fixture.outcome(fixture.service.resolveArtist(QStringLiteral("NOBODY")))->value());
    QCOMPARE(fixture.transport().requestCount(kResolvePath), 1);
    fixture.clock.advance(5 * 60'000 + 1);
    fixture.transport().script(kResolvePath,
                               FakeHttpTransport::ok(json("{'artist':{'catalogId':'7','resourceType':'artist','name':'Nobody'}}")));
    const std::optional<Result<std::optional<catalog::CatalogItem>>> found =
        fixture.outcome(fixture.service.resolveArtist(QStringLiteral("Nobody")));
    QVERIFY(found->value());
    QCOMPARE(found->value()->catalogId, QStringLiteral("7"));
    QCOMPARE(fixture.transport().requestCount(kResolvePath), 2);
    // A found artist is cached like any page.
    QVERIFY(fixture.outcome(fixture.service.resolveArtist(QStringLiteral("nobody")))->value());
    QCOMPARE(fixture.transport().requestCount(kResolvePath), 2);
    // A failure is a failure, not a miss.
    fixture.transport().script(kResolvePath, FakeHttpTransport::failed(FailureKind::Server, 500));
    QVERIFY(!fixture.outcome(fixture.service.resolveArtist(QStringLiteral("Else")))->isOk());
}

void CatalogServiceTest::theLastSearchsUploadsAreReused()
{
    const auto answer = FakeHttpTransport::ok(
        json("{'songs':[],'uploads':{'artists':[{'catalogId':'uploads-a1','name':'Maker','provider':'uploads'}]}}"));
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    fixture.transport().script(kSearchPath, answer);
    QVERIFY(fixture.outcome(fixture.service.searchAll(QStringLiteral("sky")))->isOk());
    QCOMPARE(fixture.outcome(fixture.service.uploads(QStringLiteral(" sky ")))->value().artists.size(), 1);
    QCOMPARE(fixture.transport().requestCount(kSearchPath), 1);

    // Another search, or a second try, asks.
    fixture.transport().script(kSearchPath, FakeHttpTransport::ok(json("{'songs':[]}")));
    QVERIFY(fixture.outcome(fixture.service.uploads(QStringLiteral("sea")))->value().isEmpty());
    fixture.transport().script(kSearchPath, answer);
    QCOMPARE(fixture.outcome(fixture.service.uploads(QStringLiteral("sea"), true))->value().artists.size(), 1);
    QCOMPARE(fixture.transport().requestCount(kSearchPath), 3);
}

void CatalogServiceTest::anUploadersPageOpensByItsIdAlone()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    catalog::ArtistPageLoader loader(fixture.service);
    // Called what a famous artist is called.
    const catalog::ArtistPageTarget uploader{
        .identity = {QStringLiteral("uploads-a1"), {}, QStringLiteral("Famous Name"), QStringLiteral("uploads")}};
    fixture.transport().script(kArtistPath, FakeHttpTransport::ok(json(
        "{'artist':{'catalogId':'uploads-a1','name':'Famous Name','provider':'uploads'}}")));
    const auto page = fixture.outcome(loader.load(uploader));
    QVERIFY(page && page->isOk());
    QCOMPARE(page->value().effectiveTarget.identity.catalogId, QStringLiteral("uploads-a1"));
    QCOMPARE(fixture.transport().requestCount(kResolvePath), 0);

    // Refused, it is a failure and not the famous artist.
    fixture.transport().script(kArtistPath, FakeHttpTransport::failed(FailureKind::Forbidden, 403));
    QVERIFY(!fixture.outcome(loader.load(uploader, true))->isOk());
    QCOMPARE(fixture.transport().requestCount(kResolvePath), 0);
}

void CatalogServiceTest::anArtistThePlanLeavesOutOpensByName()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    catalog::ArtistPageLoader loader(fixture.service);
    const catalog::ArtistPageTarget artist{
        .identity = {QStringLiteral("planned-a1"), {}, QStringLiteral("Mira Sol"), QStringLiteral("planned")}};
    fixture.transport().script(kArtistPath, FakeHttpTransport::failed(FailureKind::Forbidden, 403));
    fixture.transport().script(kResolvePath, FakeHttpTransport::ok(json("{}")));
    fixture.transport().script(kArtistPath, FakeHttpTransport::ok(json(
        "{'artist':{'catalogId':'b1','name':'Mira Sol','provider':'tag-b'}}")));
    const auto page = fixture.outcome(loader.load(artist));
    QVERIFY(page && page->isOk());
    QCOMPARE(page->value().effectiveTarget.identity.provider, QStringLiteral("tag-b"));
    QCOMPARE(page->value().detail.item.title, QStringLiteral("Mira Sol"));
}

void CatalogServiceTest::aSongsOwnAlbumIsUsedWhereItMust()
{
    ServiceFixture fixture;
    QVERIFY(fixture.modes.validate(kOwner));
    lmp::core::Track song;
    song.title = QStringLiteral("One");
    song.album = QStringLiteral("Tape");
    song.sourceTag = QStringLiteral("uploads");
    song.albumCatalogId = QStringLiteral("uploads-b1");
    const qsizetype sent = fixture.transport().requests.size();
    QCOMPARE(fixture.outcome(fixture.service.songAlbum(song)).value()->identity.catalogId, QStringLiteral("uploads-b1"));
    QCOMPARE(fixture.transport().requests.size(), sent);

    // A plan may leave its own album out: only when no other is found.
    song.sourceTag = QStringLiteral("planned");
    song.albumCatalogId = QStringLiteral("planned-b1");
    fixture.transport().script(kSongAlbumPath, FakeHttpTransport::failed(FailureKind::NotFound, 404));
    QCOMPARE(fixture.outcome(fixture.service.songAlbum(song)).value()->identity.catalogId, QStringLiteral("planned-b1"));
    QCOMPARE(fixture.transport().requestCount(kSongAlbumPath), 1);
}

QTEST_GUILESS_MAIN(CatalogServiceTest)
#include "tst_catalog_service.moc"
