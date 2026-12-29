#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTest>

#include "CatalogFixtures.h"
#include "core/catalog/CatalogParser.h"
#include "core/catalog/CatalogPresentation.h"

namespace catalog = lmp::core::catalog;
using catalog::ChartKind;
using catalog::ChartRef;
using catalog::ResourceType;
using lmp::test::discoveryFixture;
using lmp::test::json;
using lmp::test::jsonValue;
using lmp::test::testTags;

// The catalogue readers: the earlier parser's cases with neutral values,
// plus the fields and rules the reference client added.
class CatalogParserTest : public QObject {
    Q_OBJECT

private slots:
    void shelfPillsFollowTheIdThenTheType();
    void releaseDatesAndListsReadLikeTheReference();
    void discoveryIsRead();
    void shelvesSayWhenTheyOpenInFull();
    void shelvesSayWhatTheyAreAbout();
    void exploreTilesAreRead();
    void aCountrysMusicIsRead();
    void songsCarryTheirTrack();
    void sourceLabelsAreNeverBylines();
    void discoveryForAnotherRegionFails();
    void unsafeArtworkIsDropped();
    void globalShelfInfersItsChart();
    void chartRefsAreValidated();
    void chartPagesAreRead();
    void chartAnswersForAnotherChartFail();
    void globalChartFallsBackToKnownDescriptor();
    void regionsAreRead();
    void extraHomeShelvesAreRead();
    void singlesAndEpsAreMarked();
    void presentationRules();
    void badInputYieldsNothing();
    void searchAllIsRead();
    void pageIdsNameTheirSource();
    void remixesAndUploadsAreRead();
    void aRefusedPageSaysThePlanLeavesItOut();
    void stationsSayWhatTheyPlay();
};

void CatalogParserTest::discoveryIsRead()
{
    const lmp::core::Result<catalog::Discovery> result =
        catalog::parseDiscovery(discoveryFixture(), QStringLiteral("IN"), {{QStringLiteral("in"), QStringLiteral("India"), {}}},
                                testTags());
    QVERIFY(result.isOk());
    const catalog::Discovery& discovery = result.value();
    QCOMPARE(discovery.region, QStringLiteral("in"));
    QCOMPARE(discovery.regionName, QStringLiteral("India"));
    QVERIFY(discovery.stale);
    // The empty shelf is dropped.
    QCOMPARE(discovery.shelves.size(), 2);
    const catalog::Shelf& songs = discovery.shelves.at(0);
    QCOMPARE(songs.id, QStringLiteral("top-songs"));
    QCOMPARE(songs.type, ResourceType::Song);
    QVERIFY(songs.chart.has_value());
    QCOMPARE(songs.chart->kind, ChartKind::Global);
    // An untitled song shows as "Untitled"; one without an id is dropped.
    QCOMPARE(songs.items.size(), 2);
    QCOMPARE(songs.items.at(1).title, QStringLiteral("Untitled"));
    const catalog::CatalogItem& song = songs.items.at(0);
    QCOMPARE(song.catalogId, QStringLiteral("1811023667"));
    QCOMPARE(song.title, QStringLiteral("Sample Song"));
    QCOMPARE(song.subtitle, QStringLiteral("Sample Artist"));
    QCOMPARE(song.sourceUrl, QStringLiteral("https://catalog.example.test/albums/sample-album/tracks/1811023667"));
    QCOMPARE(song.genreNames, QStringList({QStringLiteral("Pop"), QStringLiteral("Indian Pop")}));
    QCOMPARE(song.releaseDate, QStringLiteral("2026-01-09"));

    const catalog::CatalogItem& playlist = discovery.shelves.at(1).items.at(0);
    QCOMPARE(playlist.title, QStringLiteral("Sample Playlist"));
    QCOMPARE(playlist.subtitle, QStringLiteral("Example Curator"));
    QCOMPARE(playlist.description, QStringLiteral("A sample playlist."));

    QCOMPARE(discovery.charts.size(), 3);
    QCOMPARE(discovery.charts.at(0).ref.kind, ChartKind::Global);
    QCOMPARE(discovery.charts.at(1).ref.kind, ChartKind::Genre);
    QCOMPARE(discovery.charts.at(2).ref.kind, ChartKind::City);
    QVERIFY(discovery.cityChartGroups.has_value());
    // A grouped city chart must name its region.
    QCOMPARE(discovery.cityChartGroups->indian.charts.size(), 1);
    QCOMPARE(discovery.cityChartGroups->international.charts.size(), 1);
    QCOMPARE(discovery.cityChartGroups->international.charts.at(0).ref.region, QStringLiteral("gb"));
    QVERIFY(discovery.cityChartGroups->international.partial);
    QVERIFY(discovery.moodShelf.has_value());
    QCOMPARE(discovery.moodShelf->items.size(), 2);
}

void CatalogParserTest::shelvesSayWhatTheyAreAbout()
{
    const QByteArray payload = json(
        "{'region':'in','shelves':["
        "{'id':'lands','category':'countries','title':'Lands','resourceType':'playlist','items':["
        "{'resourceType':'playlist','catalogId':'a','title':'India','countryCode':'IN'},"
        "{'resourceType':'playlist','catalogId':'b','title':'Elsewhere','countryCode':'everywhere'}]},"
        "{'id':'plain','title':'Plain','resourceType':'playlist','items':["
        "{'resourceType':'playlist','catalogId':'c','title':'C'}]}]}");
    const catalog::Discovery discovery =
        catalog::parseDiscovery(payload, QStringLiteral("in"), {}, testTags()).value();
    const catalog::Shelf& lands = discovery.shelves.at(0);
    QCOMPARE(lands.category, QStringLiteral("countries"));
    QCOMPARE(lands.items.at(0).countryCode, QStringLiteral("in"));
    QVERIFY(lands.items.at(1).countryCode.isEmpty());
    QVERIFY(discovery.shelves.at(1).category.isEmpty());
}

void CatalogParserTest::exploreTilesAreRead()
{
    const QByteArray payload = json(
        "{'storefront':'in','moodsShelf':{'id':'moods','title':'Moods','category':'moods','resourceType':'playlist',"
        "'items':[{'resourceType':'playlist','catalogId':'feel-good','title':'Feel good','opens':'playlists'}]},"
        "'genresShelf':{'id':'genres','title':'Genres','category':'genres','resourceType':'playlist',"
        "'items':[{'resourceType':'playlist','catalogId':'pop','title':'Pop','opens':'playlists'}]},"
        "'decadesShelf':{'id':'decades','title':'Decades','resourceType':'decade','items':["
        "{'decade':1980,'title':'1980s'},{'title':'No year'},{'decade':1970}]},"
        "'worldShelf':{'id':'around-the-world','title':'Around the world','resourceType':'country','items':["
        "{'country':'BR','title':'Brazil','artists':["
        "{'provider':'tag-b','catalogId':'artist-1','name':'Some Singer'}]},"
        "{'country':'jp','title':'Japan','artists':[]},"
        "{'country':'nowhere','artists':[{'provider':'tag-b','catalogId':'artist-2','name':'Another'}]}]}}");
    const catalog::Discovery discovery =
        catalog::parseDiscovery(payload, QStringLiteral("in"), {}, testTags()).value();

    QStringList categories;
    for (const catalog::Shelf& shelf : discovery.shelves) {
        categories.append(shelf.category);
    }
    QCOMPARE(categories, (QStringList{QStringLiteral("moods"), QStringLiteral("genres"), QStringLiteral("decades")}));
    QCOMPARE(discovery.shelves.at(0).items.at(0).leadsTo, catalog::PlaylistGroup::Mood);
    const catalog::Shelf& decades = discovery.shelves.at(2);
    QCOMPARE(decades.type, ResourceType::Playlist);
    QCOMPARE(decades.items.size(), 1);
    QCOMPARE(decades.items.at(0).catalogId, QStringLiteral("1980"));
    QCOMPARE(decades.items.at(0).leadsTo, catalog::PlaylistGroup::Decade);

    // A country without artists has nothing to show.
    QCOMPARE(discovery.countries.size(), 1);
    QCOMPARE(discovery.countries.at(0).code, QStringLiteral("br"));
    QCOMPARE(discovery.countries.at(0).artists.at(0).title, QStringLiteral("Some Singer"));
}

void CatalogParserTest::aCountrysMusicIsRead()
{
    const QString brazil = QStringLiteral("br");
    const auto read = [&brazil](const char* payload) {
        return catalog::parseCountryMusic(json(payload), brazil, testTags());
    };
    const auto both = read(
        "{'country':'br','popularArtistsShelf':{'items':[{'provider':'tag-b','catalogId':'a','name':'Some Singer'}]},"
        "'topSongsShelf':{'id':'top-songs','resourceType':'song','items':["
        "{'resourceType':'song','catalogId':'1','title':'One'}]}}");
    QVERIFY(both.isOk());
    QCOMPARE(both.value().popular.code, brazil);
    QCOMPARE(both.value().popular.artists.size(), 1);
    QCOMPARE(both.value().topSongs.size(), 1);

    const auto artistsOnly =
        read("{'popularArtistsShelf':{'items':[{'provider':'tag-b','catalogId':'a','name':'Some Singer'}]}}");
    QVERIFY(artistsOnly.isOk());
    QVERIFY(artistsOnly.value().topSongs.isEmpty());
    QVERIFY(!read("{'country':'br','title':'Brazil'}").isOk());
    QVERIFY(!catalog::parseCountries("{}").isOk());
}

void CatalogParserTest::songsCarryTheirTrack()
{
    const catalog::Discovery discovery =
        catalog::parseDiscovery(discoveryFixture(), QStringLiteral("in"), {}, testTags()).value();
    // A region that the service has not named has the app's own name for it.
    QCOMPARE(discovery.regionName, QStringLiteral("India"));
    const catalog::CatalogItem& song = discovery.shelves.at(0).items.at(0);
    QVERIFY(song.track.has_value());
    QCOMPARE(song.track->remoteId, QStringLiteral("tag-a:1811023667"));
    QCOMPARE(song.track->sourceTag, QStringLiteral("tag-a"));
    QCOMPARE(song.track->album, QStringLiteral("Sample Album"));
    QCOMPARE(song.track->albumCatalogId, QStringLiteral("1811023660"));
    QCOMPARE(song.track->artistCatalogId, QStringLiteral("1440817000"));
    QCOMPARE(song.track->durationText, QStringLiteral("3:35"));
    // "Pop" folds first.
    QCOMPARE(song.track->genre, QStringLiteral("Pop"));
    // Without a source address a song cannot play, so it has no track.
    QVERIFY(!discovery.shelves.at(0).items.at(1).track.has_value());

    // An id-less catalogue song is named by the catalogue tag and its id.
    const std::optional<catalog::CatalogItem> bare = catalog::parseCatalogItem(
        jsonValue("{'catalogId':'42','resourceType':'song','title':'T','sourceUrl':'https://catalog.example.test/s/42'}"),
        testTags());
    QVERIFY(bare && bare->track);
    QCOMPARE(bare->track->remoteId, QStringLiteral("tag-a:42"));
    QCOMPARE(bare->track->artist, QStringLiteral("Unknown artist"));
}

void CatalogParserTest::sourceLabelsAreNeverBylines()
{
    const catalog::Discovery discovery =
        catalog::parseDiscovery(discoveryFixture(), QStringLiteral("in"), {}, testTags()).value();
    // The whole curator is a label: no byline. A label prefix on a playlist
    // curator is dropped.
    QVERIFY(discovery.moodShelf->items.at(0).subtitle.isEmpty());
    QCOMPARE(discovery.moodShelf->items.at(1).subtitle, QStringLiteral("Fitness"));
    // Songs keep their artist untouched, apart from a whole label.
    const std::optional<catalog::CatalogItem> song = catalog::parseCatalogItem(
        jsonValue("{'catalogId':'1','resourceType':'song','title':'T','artistName':'Label A Band'}"), testTags());
    QCOMPARE(song->subtitle, QStringLiteral("Label A Band"));
    const std::optional<catalog::CatalogItem> labelled = catalog::parseCatalogItem(
        jsonValue("{'catalogId':'1','resourceType':'album','title':'T','artistName':'LABEL-A','curatorName':'Curator'}"),
        testTags());
    QCOMPARE(labelled->subtitle, QStringLiteral("Curator"));
}

void CatalogParserTest::discoveryForAnotherRegionFails()
{
    QVERIFY(!catalog::parseDiscovery(discoveryFixture(), QStringLiteral("us"), {}, testTags()).isOk());
    QVERIFY(!catalog::parseDiscovery(discoveryFixture(), QStringLiteral("india"), {}, testTags()).isOk());
}

void CatalogParserTest::unsafeArtworkIsDropped()
{
    const catalog::Discovery discovery =
        catalog::parseDiscovery(
            json("{'storefront':'in','shelves':[{'id':'top-songs','title':'Top Songs','resourceType':'song','items':["
                 "{'catalogId':'1','resourceType':'song','title':'One','artworkUrl':'javascript:alert(1)'},"
                 "{'catalogId':'2','resourceType':'song','title':'Two','artworkUrl':'/v1/music/art/abcdefghijklmnopqrstuv'},"
                 "{'catalogId':'3','resourceType':'song','title':'Three','artworkUrl':'/relative.jpg'}]}]}"),
            QStringLiteral("in"), {}, testTags())
            .value();
    QVERIFY(discovery.shelves.at(0).items.at(0).artworkUrl.isEmpty());
    // A cover link is kept as it is.
    QCOMPARE(discovery.shelves.at(0).items.at(1).artworkUrl, QStringLiteral("/v1/music/art/abcdefghijklmnopqrstuv"));
    QVERIFY(discovery.shelves.at(0).items.at(2).artworkUrl.isEmpty());
}

void CatalogParserTest::shelvesSayWhenTheyOpenInFull()
{
    const catalog::Discovery discovery =
        catalog::parseDiscovery(json("{'shelves':["
                                     "{'id':'recently-added','title':'Recently added','resourceType':'album','seeAll':true,"
                                     "'items':[{'catalogId':'a1','resourceType':'album','title':'One','artistName':'Band','releaseType':'single'}]},"
                                     "{'id':'picked','title':'Picked','resourceType':'album',"
                                     "'items':[{'catalogId':'a2','resourceType':'album','title':'Two'}]},"
                                     "{'id':'../escape','title':'Bad','resourceType':'album','seeAll':true,"
                                     "'items':[{'catalogId':'a3','resourceType':'album','title':'Three'}]}]}"),
                                QStringLiteral("in"), {}, testTags())
            .value();
    QCOMPARE(discovery.shelves.size(), 3);
    QVERIFY(discovery.shelves.at(0).seeAll);
    // A Home card says it is a single, once.
    QCOMPARE(discovery.shelves.at(0).items.at(0).releaseKind, catalog::ReleaseKind::Single);
    QCOMPARE(discovery.shelves.at(0).items.at(0).subtitle, QStringLiteral("Single · Band"));
    QCOMPARE(discovery.shelves.at(1).items.at(0).releaseKind, catalog::ReleaseKind::None);
    QVERIFY(!discovery.shelves.at(1).seeAll);
    // An id that can't go in a path never pages.
    QVERIFY(!discovery.shelves.at(2).seeAll);
    QVERIFY(catalog::isValidShelfId(u"genre-1a2b.c_d"));
    QVERIFY(!catalog::isValidShelfId(u".hidden"));
    QVERIFY(!catalog::isValidShelfId(u"a/b"));
    QVERIFY(!catalog::isValidShelfId(QString(81, QLatin1Char('a'))));
}

void CatalogParserTest::globalShelfInfersItsChart()
{
    const catalog::Discovery discovery =
        catalog::parseDiscovery(json("{'storefront':'in','shelves':[{'id':'top-albums','title':'Top Albums','resourceType':'album',"
                                     "'items':[{'catalogId':'a1','resourceType':'album','name':'Album','trackCount':3}]},"
                                     "{'id':'top-songs','title':'Mislabelled','resourceType':'album',"
                                     "'items':[{'catalogId':'a2','resourceType':'album','name':'Other'}]}]}"),
                                QStringLiteral("in"), {}, testTags())
            .value();
    QCOMPARE(discovery.shelves.size(), 2);
    QVERIFY(discovery.shelves.at(0).chart.has_value());
    QCOMPARE(discovery.shelves.at(0).chart->id, QStringLiteral("top-albums"));
    QCOMPARE(discovery.shelves.at(0).items.at(0).trackCount, 3);
    // A shelf whose id names another type's chart gets none.
    QVERIFY(!discovery.shelves.at(1).chart.has_value());
}

void CatalogParserTest::chartRefsAreValidated()
{
    QVERIFY(catalog::isValidChartRef({QStringLiteral("in"), ChartKind::Genre, QStringLiteral("14"), ResourceType::Song}));
    QVERIFY(!catalog::isValidChartRef({QStringLiteral("india"), ChartKind::Genre, QStringLiteral("14"), ResourceType::Song}));
    QVERIFY(!catalog::isValidChartRef(
        {QStringLiteral("in"), ChartKind::Genre, QStringLiteral("14/../etc"), ResourceType::Song}));
    QVERIFY(!catalog::isValidChartRef(
        {QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-artists"), ResourceType::Artist}));
    QVERIFY(!catalog::isValidChartRef(
        {QStringLiteral("in"), ChartKind::City, QStringLiteral("city-mumbai"), ResourceType::Album}));
    QVERIFY(!catalog::isValidChartRef({QStringLiteral("in"), ChartKind::Genre, QStringLiteral("14"), ResourceType::Playlist}));
    QVERIFY(!catalog::isValidChartRef({QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-hits"), ResourceType::Song}));
    QVERIFY(!catalog::isValidChartRef(
        {QStringLiteral("in"), ChartKind::Genre, QString(161, QLatin1Char('a')), ResourceType::Song}));
    // The type is singular on the wire; a plural is not a chart's type.
    QVERIFY(!catalog::parseChartRef(jsonValue("{'storefront':'in','kind':'genre','id':'14','resourceType':'songs'}")));
    QVERIFY(catalog::parseChartRef(jsonValue("{'kind':'genre','id':'14','resourceType':'song'}"),
                                   {.fallbackRegion = QStringLiteral("IN")}));
    QVERIFY(!catalog::parseChartRef(jsonValue("{'kind':'genre','id':'14','resourceType':'song'}"),
                                    {.fallbackRegion = QStringLiteral("in"), .requireExplicitRegion = true}));
}

void CatalogParserTest::chartPagesAreRead()
{
    const ChartRef topSongs{QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-songs"), ResourceType::Song};
    const lmp::core::Result<catalog::Chart> chart = catalog::parseChart(
        json("{'storefront':'in','type':'songs','id':'global:top-songs','title':'Top Songs in India','items':["
             "{'catalogId':'1','resourceType':'song','title':'One','artistName':'A'},"
             "{'catalogId':'2','resourceType':'song','title':'Two','artistName':'B'}],'nextOffset':50}"),
        topSongs, std::nullopt, testTags());
    QVERIFY(chart.isOk());
    QCOMPARE(chart.value().shelf.title, QStringLiteral("Top Songs in India"));
    QCOMPARE(chart.value().shelf.type, ResourceType::Song);
    QCOMPARE(chart.value().shelf.items.size(), 2);
    QCOMPARE(chart.value().shelf.nextOffset, std::optional<int>(50));
    QCOMPARE(chart.value().shelf.id, QStringLiteral("global:top-songs"));
    // Without a descriptor a global chart names itself.
    QCOMPARE(chart.value().descriptor.subtitle, QStringLiteral("Your music region"));

    // City and genre answers name their chart "<kind>:<id>".
    const ChartRef genre{QStringLiteral("in"), ChartKind::Genre, QStringLiteral("20"), ResourceType::Song};
    const lmp::core::Result<catalog::Chart> genreChart = catalog::parseChart(
        json("{'storefront':'in','type':'songs','id':'genre:20','title':'Top Alternative Songs',"
             "'descriptor':{'kind':'genre','id':'20','name':'Alternative','title':'Top Alternative Songs','resourceType':'song'},"
             "'items':[{'catalogId':'1','resourceType':'song','title':'One'}]}"),
        genre, std::nullopt, testTags());
    QVERIFY(genreChart.isOk());
    QCOMPARE(genreChart.value().shelf.items.size(), 1);
    QCOMPARE(genreChart.value().descriptor.name, QStringLiteral("Alternative"));

    // A null next offset ends the list, and so do negative or fractional ones.
    const lmp::core::Result<catalog::ItemPage> last = catalog::parseChartPage(
        json("{'storefront':'in','items':[],'nextOffset':null}"), topSongs, testTags());
    QVERIFY(last.isOk());
    QVERIFY(!last.value().nextOffset);
    QVERIFY(!catalog::parseNextOffset(QJsonValue(-1)));
    QVERIFY(!catalog::parseNextOffset(QJsonValue(2.5)));
    QVERIFY(!catalog::parseNextOffset(QJsonValue(QStringLiteral("soon"))));
    QCOMPARE(catalog::parseNextOffset(QJsonValue(0)), std::optional<int>(0));
}

void CatalogParserTest::chartAnswersForAnotherChartFail()
{
    const ChartRef topSongs{QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-songs"), ResourceType::Song};
    QVERIFY(!catalog::parseChart(json("{'storefront':'in','type':'albums','id':'global:top-albums','items':[]}"), topSongs,
                                 std::nullopt, testTags())
                 .isOk());
    QVERIFY(!catalog::parseChart(json("{'storefront':'india','type':'songs','id':'global:top-songs','items':[]}"),
                                 topSongs, std::nullopt, testTags())
                 .isOk());
    const ChartRef genre{QStringLiteral("in"), ChartKind::Genre, QStringLiteral("20"), ResourceType::Song};
    QVERIFY(!catalog::parseChart(
                 json("{'storefront':'in','type':'songs','id':'genre:21','descriptor':{'kind':'genre','id':'21','name':'Rock',"
                      "'title':'Top Rock Songs','resourceType':'song'},'items':[]}"),
                 genre, std::nullopt, testTags())
                 .isOk());
    const ChartRef city{QStringLiteral("in"), ChartKind::City, QStringLiteral("city-mumbai"), ResourceType::Song};
    QVERIFY(!catalog::parseChart(json("{'storefront':'in','descriptor':{'storefront':'in','kind':'city','id':'city-pune',"
                                      "'name':'Pune','title':'Top Songs in Pune','resourceType':'song'},'items':[]}"),
                                 city, std::nullopt, testTags())
                 .isOk());
    QVERIFY(!catalog::parseChart(json("{'storefront':'gb','descriptor':{'storefront':'in','kind':'city','id':'city-mumbai',"
                                      "'name':'Mumbai','title':'Top Songs in Mumbai','resourceType':'song'},'items':[]}"),
                                 city, std::nullopt, testTags())
                 .isOk());
    // A city chart needs its descriptor.
    QVERIFY(!catalog::parseChart(json("{'storefront':'in','items':[]}"), city, std::nullopt, testTags()).isOk());
    QVERIFY(!catalog::parseChartPage(
                 json("{'storefront':'in','descriptor':{'kind':'genre','id':'21','name':'Rock','title':'Rock','resourceType':'song'}}"),
                 genre, testTags())
                 .isOk());
}

void CatalogParserTest::globalChartFallsBackToKnownDescriptor()
{
    const ChartRef topSongs{QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-songs"), ResourceType::Song};
    const catalog::ChartDescriptor known{topSongs, QStringLiteral("India"), QStringLiteral("Top Songs in India"),
                                         QStringLiteral("Current music region"), {}};
    const catalog::Chart chart =
        catalog::parseChart(json("{'storefront':'in','items':[]}"), topSongs, known, testTags()).value();
    QCOMPARE(chart.descriptor.name, QStringLiteral("India"));
    QCOMPARE(chart.shelf.title, QStringLiteral("Top Songs in India"));
    const ChartRef topAlbums{QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-albums"), ResourceType::Album};
    QCOMPARE(catalog::parseChart(json("{'items':[]}"), topAlbums, std::nullopt, testTags()).value().shelf.title,
             QStringLiteral("Top Albums"));
}

void CatalogParserTest::regionsAreRead()
{
    const QList<catalog::Region> regions = catalog::parseRegions(
        json("{'storefronts':[{'code':'IN','name':'India','defaultLanguageTag':'hi-IN'},{'code':'us','name':''},"
             "{'name':'No Code'},{'code':'usa','name':'Too long'}]}"));
    QCOMPARE(regions.size(), 2);
    QCOMPARE(regions.at(0).code, QStringLiteral("in"));
    QCOMPARE(regions.at(0).defaultLanguageTag, QStringLiteral("hi-IN"));
    // A nameless region shows its code in capitals.
    QCOMPARE(regions.at(1).name, QStringLiteral("US"));
    QCOMPARE(catalog::normalizeRegionCode(QStringLiteral(" GB ")), std::optional<QString>(QStringLiteral("gb")));
}

void CatalogParserTest::extraHomeShelvesAreRead()
{
    const catalog::Discovery discovery =
        catalog::parseDiscovery(
            json("{'storefront':'in',"
                 "'newReleasesShelf':{'items':["
                 "{'catalogId':'rel-1','provider':'tag-b','title':'Stream EP','artistName':'Band','releaseType':'EP',"
                 "'sourceUrl':'https://music.example.test/rel-1'},"
                 "{'catalogId':'123','provider':'tag-a','resourceType':'album','title':'Catalogue Album'},"
                 "{'catalogId':'abc','provider':'tag-a','resourceType':'album','title':'Not numeric'},"
                 "{'catalogId':'x','provider':'other','title':'Other source'}]},"
                 "'newReleaseSongsShelf':{'title':'Fresh','items':["
                 "{'provider':'tag-a','resourceType':'song','catalogId':'77','title':'Cat Song',"
                 "'sourceUrl':'https://catalog.example.test/s/77'},"
                 "{'provider':'tag-b','track':{'id':'tag-b:v1','provider':'tag-b','title':'Stream Song','artist':'Singer',"
                 "'sourceUrl':'https://music.example.test/watch/v1'}},"
                 "{'provider':'other','track':{'id':'o:1','provider':'other','title':'Other','sourceUrl':'https://x.example.test/1'}}]},"
                 "'hitsShelf':{'items':["
                 "{'catalogId':'XPabcdefghij12','provider':'tag-b','title':'Hits','subtitle':'label a'},"
                 "{'catalogId':'XPshort','provider':'tag-b','title':'Too short'},"
                 "{'catalogId':'YYabcdefghij12','provider':'tag-b','title':'Wrong prefix'}]},"
                 "'popularArtistsShelf':{'items':["
                 "{'catalogId':'art-1','name':'Singer','provider':'tag-b','artworkUrl':'https://img.example.test/a.jpg'},"
                 "{'name':'No id','provider':'tag-b'}]}}"),
            QStringLiteral("in"), {}, testTags())
            .value();

    QVERIFY(discovery.newReleasesShelf.has_value());
    QCOMPARE(discovery.newReleasesShelf->title, QStringLiteral("New releases"));
    QCOMPARE(discovery.newReleasesShelf->items.size(), 2);
    const catalog::CatalogItem& streamRelease = discovery.newReleasesShelf->items.at(0);
    QCOMPARE(streamRelease.subtitle, QStringLiteral("EP · Band"));
    QVERIFY(streamRelease.collectionTarget.has_value());
    QCOMPARE(streamRelease.collectionTarget->provider, QStringLiteral("tag-b"));
    // The catalogue's own album opens its album page, without a target.
    QCOMPARE(discovery.newReleasesShelf->items.at(1).subtitle, QStringLiteral("Album"));
    QVERIFY(!discovery.newReleasesShelf->items.at(1).collectionTarget.has_value());

    QVERIFY(discovery.newReleaseSongsShelf.has_value());
    QCOMPARE(discovery.newReleaseSongsShelf->title, QStringLiteral("Fresh"));
    QCOMPARE(discovery.newReleaseSongsShelf->items.size(), 2);
    QCOMPARE(discovery.newReleaseSongsShelf->items.at(1).track->title, QStringLiteral("Stream Song"));

    QVERIFY(discovery.hitsShelf.has_value());
    QCOMPARE(discovery.hitsShelf->items.size(), 1);
    QCOMPARE(discovery.hitsShelf->items.at(0).externalPlaylistId, QStringLiteral("XPabcdefghij12"));
    QVERIFY(discovery.hitsShelf->items.at(0).subtitle.isEmpty());

    QVERIFY(discovery.popularArtistsShelf.has_value());
    QCOMPARE(discovery.popularArtistsShelf->items.size(), 1);
    QVERIFY(discovery.popularArtistsShelf->items.at(0).artistTarget.has_value());
    QCOMPARE(discovery.popularArtistsShelf->items.at(0).artistTarget->identity.catalogId, QStringLiteral("art-1"));

    // Without the private values those shelves stay empty.
    const catalog::Discovery inactive =
        catalog::parseDiscovery(json("{'hitsShelf':{'items':[{'catalogId':'XPabcdefghij12','provider':'tag-b','title':'Hits'}]}}"),
                                QStringLiteral("in"), {}, {})
            .value();
    QVERIFY(!inactive.hitsShelf.has_value());
}

void CatalogParserTest::singlesAndEpsAreMarked()
{
    catalog::CatalogItem one;
    one.type = ResourceType::Album;
    one.trackCount = 1;
    one.subtitle = QStringLiteral("Artist");
    catalog::CatalogItem four = one;
    four.trackCount = 4;
    catalog::CatalogItem unknown = one;
    unknown.trackCount = 0;
    const QList<catalog::CatalogItem> marked = catalog::asSinglesAndEps({one, four, unknown});
    QCOMPARE(marked.at(0).releaseKind, catalog::ReleaseKind::Single);
    QCOMPARE(marked.at(0).subtitle, QStringLiteral("Single · Artist"));
    QCOMPARE(marked.at(1).releaseKind, catalog::ReleaseKind::Ep);
    QCOMPARE(marked.at(2).releaseKind, catalog::ReleaseKind::None);
    QCOMPARE(catalog::withReleaseKind(catalog::CatalogItem{}, catalog::ReleaseKind::Ep).subtitle, QStringLiteral("EP"));
    // Who it is by, without the mark.
    QCOMPARE(catalog::bylineOf(marked.at(0)), QStringLiteral("Artist"));
    QCOMPARE(catalog::bylineOf(marked.at(2)), QStringLiteral("Artist"));
    QVERIFY(catalog::bylineOf(catalog::withReleaseKind(catalog::CatalogItem{}, catalog::ReleaseKind::Ep)).isEmpty());
}

void CatalogParserTest::presentationRules()
{
    catalog::Discovery discovery =
        catalog::parseDiscovery(discoveryFixture(), QStringLiteral("in"), {}, testTags()).value();
    const QList<catalog::ChartSection> sections = catalog::buildChartSections(discovery);
    QCOMPARE(sections.size(), 2);
    QCOMPARE(sections.at(0).id, QStringLiteral("explore"));
    // The region's own lead: one listed as a chart, one that is only a shelf.
    QStringList explore;
    for (const catalog::ChartDescriptor& chart : sections.at(0).charts) {
        explore.append(chart.ref.id + QLatin1Char(' ') + chart.name);
    }
    QCOMPARE(explore, (QStringList{QStringLiteral("top-songs India"), QStringLiteral("top-playlists India"),
                                   QStringLiteral("14 Pop")}));
    QCOMPARE(sections.at(1).id, QStringLiteral("cities"));
    // The groups replace the flat city list, home region first.
    QCOMPARE(sections.at(1).charts.size(), 2);
    QCOMPARE(sections.at(1).charts.at(0).ref.region, QStringLiteral("in"));
    QCOMPARE(sections.at(1).charts.at(1).ref.region, QStringLiteral("gb"));
    QVERIFY(sections.at(1).partial);
    discovery.cityChartGroups.reset();
    QCOMPARE(catalog::buildChartSections(discovery).at(1).charts.size(), 1);
    QVERIFY(!catalog::buildChartSections(discovery).at(1).partial);
    // With nothing but city charts there is no other section.
    discovery.shelves.clear();
    discovery.charts.removeIf([](const catalog::ChartDescriptor& chart) { return chart.ref.kind != catalog::ChartKind::City; });
    QCOMPARE(catalog::buildChartSections(discovery).size(), 1);
    QCOMPARE(catalog::buildChartSections(discovery).at(0).id, QStringLiteral("cities"));

    QCOMPARE(catalog::chartPreviewCount(25), 18);
    QCOMPARE(catalog::chartPreviewCount(3), 3);
    QCOMPARE(catalog::moodPreviewCount(25), 12);
    QVERIFY(!catalog::chartSectionShowsSeeAll(4));
    QVERIFY(catalog::chartSectionShowsSeeAll(5));

    catalog::Detail album;
    album.item.type = ResourceType::Album;
    album.item.artworkUrl = QStringLiteral("https://img.example.test/album.jpg");
    lmp::core::Track withCover;
    withCover.artworkUrl = QStringLiteral("https://img.example.test/song.jpg");
    album.tracks = {lmp::core::Track{}, withCover};
    catalog::applyAlbumArtworkToTracks(album);
    QCOMPARE(album.tracks.at(0).artworkUrl, album.item.artworkUrl);
    QCOMPARE(album.tracks.at(1).artworkUrl, album.item.artworkUrl);
    catalog::Detail playlist;
    playlist.item.type = ResourceType::Playlist;
    playlist.item.artworkUrl = QStringLiteral("https://img.example.test/playlist.jpg");
    playlist.tracks = {lmp::core::Track{}};
    catalog::applyAlbumArtworkToTracks(playlist);
    QVERIFY(playlist.tracks.at(0).artworkUrl.isEmpty());
}

void CatalogParserTest::badInputYieldsNothing()
{
    const char* const malformed[] = {
        "",
        "not json at all",
        "{",
        "[]",
        "null",
        "{'shelves': 'not an array'}",
        "{'shelves': [null, 42, 'text']}",
        "{'shelves': [{'id': 7, 'title': true, 'items': [{'title': 5}]}]}",
        "{'storefronts': {'code': 'in'}}",
        "{'items': [{'durationMs': 'long'}], 'nextOffset': 'soon'}",
    };
    const ChartRef topSongs{QStringLiteral("in"), ChartKind::Global, QStringLiteral("top-songs"), ResourceType::Song};
    for (const char* text : malformed) {
        const QByteArray payload = json(text);
        const lmp::core::Result<catalog::Discovery> discovery =
            catalog::parseDiscovery(payload, QStringLiteral("in"), {}, testTags());
        QVERIFY(!discovery.isOk() || discovery.value().shelves.isEmpty());
        QVERIFY(catalog::parseRegions(payload).isEmpty());
        const lmp::core::Result<catalog::ItemPage> page = catalog::parseChartPage(payload, topSongs, testTags());
        QVERIFY(!page.isOk() || (page.value().items.isEmpty() && !page.value().nextOffset));
    }
}

void CatalogParserTest::searchAllIsRead()
{
    const catalog::SearchAll found = catalog::parseSearchAll(
        json("{'songs':[{'id':'tag-b:s1','provider':'tag-b','title':'One','artist':'A','sourceUrl':'https://music.example.test/s1'},"
             "{'id':'tag-b:s2','provider':'tag-b','title':'Two','artist':'B','sourceUrl':'https://music.example.test/s2'}],"
             "'top':{'kind':'song','item':{'id':'tag-b:s2','provider':'tag-b','title':'Two','sourceUrl':'https://music.example.test/s2'}},"
             "'artists':[{'catalogId':'a1','name':'A','provider':'tag-b'},{'name':'No id'}],"
             "'albums':[{'provider':'tag-a','resourceType':'album','catalogId':'77','name':'Cat Album','releaseType':'single'},"
             "{'provider':'tag-a','resourceType':'album','catalogId':'x7','name':'Bad id'},"
             "{'provider':'tag-b','catalogId':'r1','name':'Stream Album','releaseType':'album'}],"
             "'playlists':[{'provider':'tag-a','resourceType':'playlist','catalogId':'pl.abc','name':'Editorial'},"
             "{'provider':'tag-b','catalogId':'XPabcdefghij12','title':'External'},"
             "{'provider':'server','resourceType':'playlist','catalogId':'list-1','title':'Hosted','curatorName':'Someone'},"
             "{'provider':'server','resourceType':'album','catalogId':'album-1','title':'Not a playlist'}]}"),
        testTags());
    QCOMPARE(found.songs.size(), 2);
    QCOMPARE(found.topKind, QStringLiteral("song"));
    QCOMPARE(found.topSongIndex, 1);
    QCOMPARE(found.artists.size(), 1);
    QCOMPARE(found.artists.at(0).subtitle, QStringLiteral("Artist"));
    QCOMPARE(found.albums.size(), 2);
    QCOMPARE(found.albums.at(0).releaseKind, catalog::ReleaseKind::Single);
    QVERIFY(found.albums.at(1).collectionTarget.has_value());
    QCOMPARE(found.playlists.size(), 3);
    QCOMPARE(found.playlists.at(1).externalPlaylistId, QStringLiteral("XPabcdefghij12"));
    const catalog::CatalogItem& hosted = found.playlists.at(2);
    QCOMPARE(hosted.catalogId, QStringLiteral("list-1"));
    QCOMPARE(hosted.subtitle, QStringLiteral("Someone"));
    QVERIFY(hosted.externalPlaylistId.isEmpty());
    // Lists of their own, from a server that keeps them apart.
    QVERIFY(found.videos.isEmpty() && found.podcasts.isEmpty() && found.stations.isEmpty());
    const catalog::SearchAll apart = catalog::parseSearchAll(
        json("{'songs':[],'videos':[{'id':'server:v1','provider':'server','title':'Live','sourceUrl':'https://music.example.test/v1'}],"
             "'podcasts':[{'provider':'server','resourceType':'playlist','catalogId':'show-1','title':'Daily Talk'}],"
             "'stations':[{'id':'server:r1','provider':'server','title':'Radio One','sourceUrl':'https://music.example.test/r1'}]}"),
        testTags());
    QCOMPARE(apart.videos.size(), 1);
    QCOMPARE(apart.podcasts.at(0).catalogId, QStringLiteral("show-1"));
    QCOMPARE(apart.stations.at(0).title, QStringLiteral("Radio One"));
    // A top song that is not among the songs, or an unusable top card, is none.
    const catalog::SearchAll lost = catalog::parseSearchAll(
        json("{'songs':[],'top':{'kind':'song','item':{'id':'tag-b:zz','provider':'tag-b','title':'Gone','sourceUrl':'https://music.example.test/z'}}}"),
        testTags());
    QVERIFY(lost.topKind.isEmpty());
    const catalog::SearchAll artistTop =
        catalog::parseSearchAll(json("{'top':{'kind':'artist','item':{'catalogId':'a1','name':'A','provider':'tag-b'}}}"), testTags());
    QCOMPARE(artistTop.topKind, QStringLiteral("artist"));
    QVERIFY(artistTop.topItem.has_value());
}

void CatalogParserTest::pageIdsNameTheirSource()
{
    using catalog::PageSource;
    const catalog::SourceTags tags = testTags();
    QCOMPARE(tags.pageSource(u"uploads-artist.7_x"), PageSource::Upload);
    QCOMPARE(tags.pageSource(u"planned-42"), PageSource::Plan);
    QCOMPARE(tags.pageSource(QString(QStringLiteral("uploads-") + QString(200, QLatin1Char('a')))), PageSource::Upload);
    QVERIFY(tags.isPlaylistPageId(u"planned-42"));
    QVERIFY(tags.isPlaylistPageId(u"XPabcdefghij12"));

    for (const QString& id :
         {QString(), QStringLiteral("uploads"), QStringLiteral("uploads-"), QStringLiteral("-uploads"),
          QStringLiteral("other-42"), QStringLiteral("Uploads-42"), QStringLiteral("uploads-a/b"),
          QStringLiteral("uploads-a b"), QStringLiteral("uploads-a?b=c"),
          QString(QStringLiteral("uploads-") + QString(201, QLatin1Char('a')))}) {
        QCOMPARE(tags.pageSource(id), PageSource::Other);
        QVERIFY(!tags.isPlaylistPageId(id));
    }

    // Another server's page may have an id that looks the same.
    QCOMPARE(tags.pageSource(u"uploads", u"uploads-42"), PageSource::Upload);
    QCOMPARE(tags.pageSource(u"server", u"uploads-42"), PageSource::Other);
    QCOMPARE(tags.pageSource(QString(), u"uploads-42"), PageSource::Other);
    // A build without the lists knows none.
    QCOMPARE(catalog::SourceTags{}.pageSource(u"uploads-42"), PageSource::Other);
}

void CatalogParserTest::remixesAndUploadsAreRead()
{
    const catalog::SearchAll found = catalog::parseSearchAll(
        json("{'songs':[],"
             "'playlists':[{'provider':'planned','catalogId':'planned-p1','title':'Released'}],"
             "'uploads':{"
             "'songs':[{'id':'uploads:s1','provider':'uploads','title':'One (Remix)','artist':'Maker',"
             "'sourceUrl':'https://uploads.example.test/s1'},{'title':'No address'}],"
             "'artists':[{'catalogId':'uploads-a1','name':'Maker','provider':'uploads'}],"
             "'albums':[{'catalogId':'uploads-b1','name':'Tape','provider':'uploads','releaseType':'album'}],"
             "'playlists':[{'catalogId':'uploads-p1','title':'Set','provider':'uploads','subtitle':'label a'},"
             "{'catalogId':'other-p2','title':'Unknown source','provider':'other'},"
             "{'catalogId':'uploads-p3','title':'','provider':'uploads'}]}}"),
        testTags());
    const catalog::Uploads& uploads = found.uploads;
    QCOMPARE(uploads.songs.size(), 1);
    QCOMPARE(uploads.songs.at(0).track->title, QStringLiteral("One (Remix)"));
    QCOMPARE(uploads.artists.at(0).catalogId, QStringLiteral("uploads-a1"));
    QCOMPARE(uploads.albums.at(0).title, QStringLiteral("Tape"));
    QCOMPARE(uploads.playlists.size(), 1);
    QCOMPARE(uploads.playlists.at(0).externalPlaylistId, QStringLiteral("uploads-p1"));
    // The name of a source is never shown.
    QCOMPARE(uploads.playlists.at(0).subtitle, QString());
    QCOMPARE(uploads.types(), (QList<catalog::ResourceType>{ResourceType::Song, ResourceType::Artist,
                                                            ResourceType::Album, ResourceType::Playlist}));
    QCOMPARE(uploads.leadingType(), ResourceType::Song);
    // Official releases stand among the rest.
    QCOMPARE(found.playlists.at(0).externalPlaylistId, QStringLiteral("planned-p1"));

    // Without songs, an album says more than an uploader's name.
    catalog::Uploads noSongs = uploads;
    noSongs.songs.clear();
    QCOMPARE(noSongs.leadingType(), ResourceType::Album);
    noSongs.albums.clear();
    QCOMPARE(noSongs.leadingType(), ResourceType::Artist);

    const catalog::Uploads none = catalog::parseSearchAll(json("{'songs':[],'uploads':'soon'}"), testTags()).uploads;
    QVERIFY(none.isEmpty());
    QVERIFY(none.types().isEmpty());
    QCOMPARE(none.leadingType(), ResourceType::Unknown);
}

void CatalogParserTest::aRefusedPageSaysThePlanLeavesItOut()
{
    using catalog::PageSource;
    using lmp::core::Failure;
    using lmp::core::FailureKind;
    const QString otherwise = QStringLiteral("Try again.");
    const Failure refused = Failure::of(FailureKind::Forbidden, {}, 403);
    QCOMPARE(catalog::pageFailureText(refused, PageSource::Plan, otherwise),
             QStringLiteral("Your plan doesn't include this music."));
    QCOMPARE(catalog::pageFailureText(refused, PageSource::Upload, otherwise), otherwise);
    QCOMPARE(catalog::pageFailureText(Failure::of(FailureKind::Timeout), PageSource::Plan, otherwise), otherwise);
}

void CatalogParserTest::releaseDatesAndListsReadLikeTheReference()
{
    using lmp::core::catalog::CatalogItem;
    using lmp::core::catalog::ResourceType;
    QCOMPARE(lmp::core::catalog::releaseDateLabel(QStringLiteral("2024-03-12")), QStringLiteral("12 Mar 2024"));
    QCOMPARE(lmp::core::catalog::releaseDateLabel(QStringLiteral("2024")), QStringLiteral("2024"));
    QCOMPARE(lmp::core::catalog::releaseDateLabel(QStringLiteral("2024-99-99")), QStringLiteral("2024"));
    CatalogItem album;
    album.type = ResourceType::Album;
    CatalogItem song = album;
    song.track = lmp::core::Track{};
    QVERIFY(lmp::core::catalog::isReleaseList({album, album}));
    QVERIFY(!lmp::core::catalog::isReleaseList({album, song}));
    QVERIFY(!lmp::core::catalog::isReleaseList({}));
}

void CatalogParserTest::shelfPillsFollowTheIdThenTheType()
{
    using lmp::core::catalog::ResourceType;
    using lmp::core::catalog::shelfPillLabel;
    QCOMPARE(shelfPillLabel(QStringLiteral("top-songs"), ResourceType::Song), QStringLiteral("Trending"));
    QCOMPARE(shelfPillLabel(QStringLiteral("ALBUMS"), ResourceType::Album), QStringLiteral("Discography"));
    QCOMPARE(shelfPillLabel(QStringLiteral("similar-artists"), ResourceType::Artist), QStringLiteral("Discover"));
    QCOMPARE(shelfPillLabel(QStringLiteral("something-else"), ResourceType::Playlist), QStringLiteral("Collections"));
    QCOMPARE(shelfPillLabel(QStringLiteral("something-else"), ResourceType::Song), QStringLiteral("Music"));
    QVERIFY(shelfPillLabel(QStringLiteral("something-else"), ResourceType::Unknown).isEmpty());
}

void CatalogParserTest::stationsSayWhatTheyPlay()
{
    const QByteArray payload = json(
        "{'stations':["
        "{'id':'a','title':'One','artist':'hits, music','sourceUrl':'https://radio.example.test/a','languages':['tamil'],'tags':['hits','music','pop']},"
        "{'id':'b','title':'Two','artist':'Brazil','sourceUrl':'https://radio.example.test/b'}]}");
    const lmp::core::Result<QList<lmp::core::Track>> stations = catalog::parseStations(payload);
    QVERIFY(stations.isOk());
    QCOMPARE(stations.value().size(), 2);
    QCOMPARE(stations.value().at(0).artist, QStringLiteral("Tamil, Pop"));
    QCOMPARE(stations.value().at(1).artist, QStringLiteral("Brazil"));

    const catalog::SearchAll found = catalog::parseSearchAll(payload, testTags());
    QCOMPARE(found.stations.at(0).artist, QStringLiteral("Tamil, Pop"));
}

QTEST_GUILESS_MAIN(CatalogParserTest)
#include "tst_catalog_parser.moc"
