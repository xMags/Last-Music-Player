#include <QObject>
#include <QString>
#include <QTest>

#include <optional>

#include "CatalogFixtures.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/model/CatalogSourceKey.h"

namespace addon = lmp::core::addon;
namespace catalog = lmp::core::catalog;
using catalog::ServiceBroadcast;
using lmp::core::FailureKind;
using lmp::core::Result;
using lmp::core::Track;
using lmp::test::json;

namespace {

const QString kStation = QStringLiteral("11111111-2222-4333-8444-555555555551");
const QString kEpisode = QStringLiteral("4021-0a1b2c3d4e5f0a1b2c3d4e5f");
const QString kCover = QStringLiteral("/v1/music/art/abcdefghijklmnopqrstuv");

} // namespace

// Live radio and podcasts as the built-in account service sends them.
class ServiceBroadcastsTest : public QObject {
    Q_OBJECT

private slots:
    void stationsPlayByTheirId();
    void incompleteStationsAreLeftOut();
    void podcastsHavePages();
    void aPodcastBringsItsEpisodes();
    void anotherShapeIsAFailure();
    void broadcastsAreToldFromSongs();
    void idsOfOtherDevicesBecomeTracks();
    void addressesAreRead();
};

void ServiceBroadcastsTest::stationsPlayByTheirId()
{
    const Result<QList<Track>> stations = catalog::parseServiceStations(json(
        "{'stations':[{'id':'11111111-2222-4333-8444-555555555551','name':'Example FM','about':'Jazz, Chill','sound':'jazz',"
        "'artworkUrl':'/v1/music/art/abcdefghijklmnopqrstuv'},"
        "{'id':'11111111-2222-4333-8444-555555555552','name':'Quiet FM'}]}"));
    QVERIFY(stations.isOk());
    QCOMPARE(stations.value().size(), 2);

    const Track& station = stations.value().constFirst();
    QCOMPARE(station.title, QStringLiteral("Example FM"));
    QCOMPARE(station.artist, QStringLiteral("Jazz, Chill"));
    QCOMPARE(station.genre, QStringLiteral("jazz"));
    QCOMPARE(station.artworkUrl, kCover);
    QCOMPARE(station.remoteId, QStringLiteral("station:") + kStation);
    // The one address the app has for stations of its own.
    QCOMPARE(station.sourceUrl, QStringLiteral("https://radiometa.addon.invalid/stations/") + kStation);
    QVERIFY(addon::isStation(station));
    QVERIFY(!lmp::core::catalogSourceKey(station).isEmpty());
    QCOMPARE(catalog::serviceBroadcastOf(station), (ServiceBroadcast{ServiceBroadcast::Kind::Station, kStation}));

    QCOMPARE(stations.value().at(1).artist, QStringLiteral("Quiet FM"));
}

void ServiceBroadcastsTest::incompleteStationsAreLeftOut()
{
    const Result<QList<Track>> stations = catalog::parseServiceStations(
        json("{'stations':[{'id':'../address','name':'Odd'},{'id':'11111111-2222-4333-8444-555555555551'},5]}"));
    QVERIFY(stations.isOk());
    QVERIFY(stations.value().isEmpty());
}

void ServiceBroadcastsTest::podcastsHavePages()
{
    const Result<QList<catalog::CatalogItem>> podcasts = catalog::parseServicePodcasts(json(
        "{'topics':[],'shows':[{'id':'4021','name':'Daily Talk','host':'Mira Sol','about':'',"
        "'episodeCount':240,'artworkUrl':'/v1/music/art/abcdefghijklmnopqrstuv'},{'id':'7'}]}"));
    QVERIFY(podcasts.isOk());
    QCOMPARE(podcasts.value().size(), 1);

    const catalog::CatalogItem& podcast = podcasts.value().constFirst();
    QCOMPARE(podcast.type, catalog::ResourceType::Playlist);
    QCOMPARE(podcast.title, QStringLiteral("Daily Talk"));
    QCOMPARE(podcast.subtitle, QStringLiteral("Mira Sol"));
    QCOMPARE(podcast.trackCount, 240);
    QCOMPARE(podcast.artworkUrl, kCover);
    QVERIFY(podcast.collectionTarget.has_value());
    QCOMPARE(catalog::servicePodcastId(*podcast.collectionTarget), QStringLiteral("4021"));
    // An addon's podcast is not the service's.
    QVERIFY(!catalog::servicePodcastId(
        addon::addonPageIdentity({QStringLiteral("music"), addon::AddonItemKind::Podcast, QStringLiteral("7")}, {})));
}

void ServiceBroadcastsTest::aPodcastBringsItsEpisodes()
{
    const Result<catalog::Detail> page = catalog::parseServicePodcast(json(
        "{'show':{'id':'4021','name':'Daily Talk','host':'Mira Sol','about':'About the day.',"
        "'episodeCount':240,'artworkUrl':'/v1/music/art/abcdefghijklmnopqrstuv'},"
        "'episodes':[{'id':'4021-0a1b2c3d4e5f0a1b2c3d4e5f','showId':'4021','showName':'Daily Talk',"
        "'title':'The first one','publishedAt':'2026-12-27T04:00:00.000Z','durationSec':1830},"
        "{'id':'../1','title':'Odd'},{'id':'4021-0b'}],'total':240,'nextOffset':100}"));
    QVERIFY(page.isOk());
    QCOMPARE(page.value().item.description, QStringLiteral("About the day."));
    QCOMPARE(page.value().nextOffset, 100);
    QCOMPARE(page.value().tracks.size(), 1);

    const Track& episode = page.value().tracks.constFirst();
    QCOMPARE(episode.title, QStringLiteral("The first one"));
    QCOMPARE(episode.artist, QStringLiteral("Daily Talk"));
    QCOMPARE(episode.album, QStringLiteral("Daily Talk"));
    QCOMPARE(episode.dateAdded, QStringLiteral("2026-12-27"));
    QCOMPARE(episode.durationSeconds, 1830.0);
    QCOMPARE(episode.durationText, QStringLiteral("30:30"));
    QCOMPARE(episode.artworkUrl, kCover);
    QCOMPARE(episode.remoteId, QStringLiteral("episode:") + kEpisode);
    QVERIFY(addon::isEpisode(episode));
    QVERIFY(catalog::isServiceEpisode(episode));
    QCOMPARE(catalog::serviceBroadcastOf(episode), (ServiceBroadcast{ServiceBroadcast::Kind::Episode, kEpisode}));

    // It leads back to its podcast.
    const auto podcast = addon::addonAlbumOf(episode);
    QVERIFY(podcast.has_value());
    QCOMPARE(catalog::servicePodcastId(*podcast), QStringLiteral("4021"));

    const Result<catalog::Detail> last = catalog::parseServicePodcast(
        json("{'show':{'id':'7','name':'Short'},'episodes':[],'total':0,'nextOffset':null}"));
    QVERIFY(!last.value().nextOffset);
}

void ServiceBroadcastsTest::anotherShapeIsAFailure()
{
    QCOMPARE(catalog::parseServiceStations("{}").failure().kind, FailureKind::InvalidResponse);
    QCOMPARE(catalog::parseServicePodcasts("nope").failure().kind, FailureKind::InvalidResponse);
    QCOMPARE(catalog::parseServicePodcast(json("{'episodes':[]}")).failure().kind, FailureKind::InvalidResponse);
}

void ServiceBroadcastsTest::broadcastsAreToldFromSongs()
{
    Track track;
    track.sourceKind = QStringLiteral("remote");
    track.sourceUrl = QStringLiteral("https://music.example.test/t/1");
    QVERIFY(!catalog::serviceBroadcastOf(track));
    track.sourceUrl = QStringLiteral("https://music.addon.invalid/episodes/1");
    QVERIFY(addon::isEpisode(track));
    QVERIFY(!catalog::serviceBroadcastOf(track));
    QVERIFY(!catalog::isServiceEpisode(track));
}

void ServiceBroadcastsTest::idsOfOtherDevicesBecomeTracks()
{
    const std::optional<Track> station = catalog::trackOfServiceId(QStringLiteral("station:") + kStation);
    QVERIFY(station && addon::isStation(*station));
    const std::optional<Track> episode = catalog::trackOfServiceId(QStringLiteral("episode:") + kEpisode);
    QVERIFY(episode && addon::isEpisode(*episode));
    QCOMPARE(episode->albumCatalogId, QStringLiteral("4021"));

    QVERIFY(!catalog::trackOfServiceId(QStringLiteral("song-1")));
    QVERIFY(!catalog::trackOfServiceId(QStringLiteral("station:1")));
    QVERIFY(!catalog::trackOfServiceId(QStringLiteral("episode:")));
    QVERIFY(!catalog::trackOfServiceId(QStringLiteral("episode:../1")));
}

void ServiceBroadcastsTest::addressesAreRead()
{
    const Result<catalog::BroadcastAddress> address = catalog::parseBroadcastAddress(
        json("{'url':'https://radio.example.test/live','relayUrl':'https://media.example.test/v1/stream/stations/1',"
             "'isQuiet':true}"));
    QVERIFY(address.isOk());
    QCOMPARE(address.value().own, QUrl(QStringLiteral("https://radio.example.test/live")));
    QCOMPARE(address.value().relay, QStringLiteral("https://media.example.test/v1/stream/stations/1"));
    QVERIFY(address.value().isQuiet);

    QVERIFY(!catalog::parseBroadcastAddress(json("{'url':'file:///C:/a.mp3'}")).isOk());
    QVERIFY(!catalog::parseBroadcastAddress(json("{'url':'http://radio.example.test/live'}")).isOk());
    QVERIFY(!catalog::parseBroadcastAddress("{}").isOk());
}

QTEST_GUILESS_MAIN(ServiceBroadcastsTest)
#include "tst_service_broadcasts.moc"
