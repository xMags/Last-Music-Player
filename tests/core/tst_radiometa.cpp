#include <QHash>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include <memory>

#include "FakeHttpTransport.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/radiometa/RadiometaSource.h"
#include "core/radiometa/StationList.h"
#include "core/radiometa/StationName.h"
#include "core/radiometa/StationRanking.h"

namespace radiometa = lmp::core::radiometa;
using lmp::core::FailureKind;
using lmp::core::Track;
using lmp::test::FakeHttpTransport;
using radiometa::RadiometaSource;
using radiometa::StationEntry;

namespace {

const QString kUuid = QStringLiteral("960cf833-0601-11e8-ae97-52543be04c81");
const QString kServersPath = QStringLiteral("/json/servers");
const QString kSearchPath = QStringLiteral("/json/stations/search");
const QString kAddressPath = QStringLiteral("/json/url/") + kUuid;

[[nodiscard]] QByteArray stationJson(const QByteArray& name, const QByteArray& address, const QByteArray& more = {})
{
    return "{\"stationuuid\":\"" + kUuid.toLatin1() + "\",\"name\":\"" + name + "\",\"url_resolved\":\"" + address
        + "\",\"codec\":\"MP3\",\"hls\":0" + more + '}';
}

[[nodiscard]] QStringList titlesOf(const QList<Track>& stations)
{
    QStringList titles;
    for (const Track& station : stations) {
        titles.append(station.title);
    }
    return titles;
}

} // namespace

class RadiometaTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void broadcastersComeBeforeRentedStreams();
    void frequenciesCount_data();
    void frequenciesCount();
    void aStationHasOneKeyPerQuality();
    void namesAreTidied_data();
    void namesAreTidied();
    void onlyPlayableStationsAreListed();
    void listsHaveAnEnd();
    void aCountryAndANameAreAskedFor();
    void theNextServerIsAskedWhenOneFails();
    void listsAreKeptForADay();
    void aStationPlaysFromItsBroadcaster();
    void aStationPlaysWhileTheDirectoryIsAway();
    void otherTracksAreRefused();
    void addonsNameTheSameStations();

private:
    [[nodiscard]] static Track station();
    void listServers(const QByteArray& names);

    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<RadiometaSource> m_source;
};

void RadiometaTest::init()
{
    m_source.reset();
    m_network = std::make_unique<FakeHttpTransport>();
    m_folder = std::make_unique<QTemporaryDir>();
    QVERIFY(m_folder->isValid());
    m_source = std::make_unique<RadiometaSource>(RadiometaSource::Dependencies{
        .transport = *m_network, .userAgent = "Test/1", .answersFolder = m_folder->path()});
}

Track RadiometaTest::station()
{
    return radiometa::stationsIn('[' + stationJson("Example FM", "http://a") + ']', 1).value().constFirst();
}

void RadiometaTest::listServers(const QByteArray& names)
{
    m_network->script(kServersPath, FakeHttpTransport::ok(names));
}

void RadiometaTest::broadcastersComeBeforeRentedStreams()
{
    const auto entry = [](const char* name, const char* address, int clicks, bool isInPieces = false) {
        StationEntry station;
        station.name = QString::fromLatin1(name);
        station.address = QString::fromLatin1(address);
        station.clicks = clicks;
        station.isInPieces = isInPieces;
        return station;
    };
    StationEntry culture = entry("Culture", "https://culture.example.com/live", 310);
    culture.tags = QStringLiteral("talk,Public Radio");
    const QList<StationEntry> stations = radiometa::ranked({
        entry("One Singer Radio", "https://stream.zeno.fm/a", 2000),
        entry("My Hits", "http://music.example.com:8010/radio.mp3", 1900),
        entry("World News HD (720P)", "https://tv.example.com/a.m3u8", 9000, true),
        entry("National Service", "https://live.example.com/a.m3u8", 600, true),
        entry("City 98.3 FM", "https://city.example.com/live", 300),
        culture,
        entry("Web Hits", "https://web.example.com/live", 500),
    });
    QStringList names;
    for (const StationEntry& station : stations) {
        names.append(station.name);
    }
    QCOMPARE(names.join(u'|'),
             QStringLiteral("National Service|City 98.3 FM|Culture|Web Hits|My Hits|One Singer Radio"));
}

void RadiometaTest::frequenciesCount_data()
{
    QTest::addColumn<bool>("isOnAir");
    for (const char* name : {"Radio Mirchi 98.3 Chennai", "93.5 jamshedpur", "Rock 89,1 FM", "Lyca 1458 AM"}) {
        QTest::newRow(name) << true;
    }
    for (const char* name : {"Radio 24", "80s80s Radio", "Hits 2000s", "Mix 128.5", "5 AM Club"}) {
        QTest::newRow(name) << false;
    }
}

void RadiometaTest::frequenciesCount()
{
    QFETCH(const bool, isOnAir);
    StationEntry named;
    named.name = QString::fromLatin1(QTest::currentDataTag());
    named.address = QStringLiteral("https://a.example.com/");
    named.clicks = 100;
    StationEntry other = named;
    other.name = QStringLiteral("Other");
    other.clicks = 200;
    QCOMPARE(radiometa::ranked({other, named}).constFirst().name == named.name, isOnAir);
}

void RadiometaTest::aStationHasOneKeyPerQuality()
{
    const auto key = [](const char* name) { return radiometa::stationKey(QString::fromUtf8(name)); };
    QCOMPARE(key("BBC Radio 2 (128k)"), key("BBC Radio 2"));
    QCOMPARE(key("FIP - HLS"), key("fip"));
    QCOMPARE(key("Groove 320 kbps AAC"), key("Groove"));
    QVERIFY(key("Radio 1") != key("Radio 2"));
    QVERIFY(key("न्यूज़") != key("रेडियो"));
    QVERIFY(key("128k") != key("320k"));
}

void RadiometaTest::namesAreTidied_data()
{
    QTest::addColumn<QString>("tidy");
    const auto row = [](const char* name, const char* tidy) { QTest::newRow(name) << QString::fromUtf8(tidy); };
    row(" Example FM ", "Example FM");
    row("evergreen-tamil-radio", "Evergreen Tamil Radio");
    row("friends tamil fm", "Friends Tamil FM");
    row("Example_Dance", "Example Dance");
    row("Example Radio 2 (128k)", "Example Radio 2");
    row("Example 106.2 [AAC]", "Example 106.2");
    row("Example (London, UK) 48k aac+", "Example (London, UK)");
    row("Example - The best of the 1980s", "Example - The best of the 1980s");
    row("Coast-FM", "Coast FM");
    row("80s80s", "80s80s");
    row("रेडियो", "रेडियो");
    row("128k", "128k");
    row("BBC Radio 1 Dance (Official HLS)", "BBC Radio 1 Dance (Official)");
    row("📺 Example World", "Example World");
    row(".977 Country", ".977 Country");
    row("City 100 - The home of all the hits from the 80s", "City 100 - The home of all the hits from the 80s");
    row("# TOP 100 - DJ MIXES --- Pop, Rock, Dance, House, Techno, Trance, Electro, Hip-Hop", "TOP 100");
    row("#CLUB HITS -> TOP 100 || HOUSE, EDM, DEEP HOUSE, TECH HOUSE, TECHNO, MELODIC", "CLUB HITS");
    row("0R - JAZZ LOUNGE || Jazz, Piano, Lounge, Smooth, Chill, Relax, Soft, Acoustic", "0R - JAZZ LOUNGE");
    row("Your Radio for House, EDM, Electro, Dance, Mashup, Techno, Bootleg, Charts, Top40", "Your Radio for House");
}

void RadiometaTest::namesAreTidied()
{
    QFETCH(const QString, tidy);
    QCOMPARE(radiometa::tidyStationName(QString::fromUtf8(QTest::currentDataTag())), tidy);
}

void RadiometaTest::onlyPlayableStationsAreListed()
{
    const QByteArray answer = '['
        + stationJson(" Example FM ", "http://a",
                      R"(,"favicon":"https://example.com/logo.png","countrycode":"IN","language":"hindi","clickcount":9)")
        + ',' + stationJson("The same again", "http://a") + ',' + stationJson("example fm (128k)", "http://e") + ','
        + QByteArray(stationJson("In pieces", "http://b", R"(,"favicon":"http://example.com/logo.png")"))
              .replace(R"("MP3","hls":0)", R"("AAC,H.264","hls":1)")
        + ',' + stationJson("Another format", "http://c").replace("MP3", "FLAC") + ','
        + stationJson("Not an id", "http://d").replace(kUuid.toLatin1(), "../url") + ",7,{}]";
    const auto listed = radiometa::stationsIn(answer, 60);
    QVERIFY(listed);
    QCOMPARE(titlesOf(listed.value()), QStringList({QStringLiteral("Example FM"), QStringLiteral("In pieces")}));

    const Track& station = listed.value().constFirst();
    QCOMPARE(station.artist, QStringLiteral("Hindi"));
    QCOMPARE(station.artworkUrl, QStringLiteral("https://example.com/logo.png"));
    QVERIFY(station.isRemote());
    QVERIFY(lmp::core::addon::isStation(station));
    QVERIFY(radiometa::isRadiometaStation(station));
    QCOMPARE(radiometa::directoryStationId(station), std::optional(kUuid));
    QCOMPARE(radiometa::asAccountStation(station).remoteId, QStringLiteral("radiometa-") + kUuid);
    // A picture is only fetched over a safe connection.
    QCOMPARE(listed.value().last().artworkUrl, QString());

    QVERIFY(!radiometa::stationsIn("<html></html>", 60));
}

void RadiometaTest::listsHaveAnEnd()
{
    QByteArrayList stations;
    for (int number = 0; number < 5; ++number) {
        const QByteArray name(1, static_cast<char>('a' + number));
        stations.append(stationJson(name, "http://" + name));
    }
    QCOMPARE(radiometa::stationsIn('[' + stations.join(',') + ']', 3).value().size(), 3);
}

void RadiometaTest::aCountryAndANameAreAskedFor()
{
    listServers(R"([{"name":"de1.api.radio-browser.info"},{"name":"de1.api.radio-browser.info"},{"name":"evil.example"}])");
    (void)m_source->stations({}, QStringLiteral("in"));
    QTRY_COMPARE(m_network->requestCount(kSearchPath), 1);
    const lmp::core::net::HttpRequest& popular = m_network->requests.constLast();
    QCOMPARE(popular.url.host(), QStringLiteral("de1.api.radio-browser.info"));
    QCOMPARE(popular.header("User-Agent"), QByteArray("Test/1"));
    QCOMPARE(QUrlQuery(popular.url).queryItemValue(QStringLiteral("countrycode")), QStringLiteral("IN"));
    QVERIFY(!QUrlQuery(popular.url).hasQueryItem(QStringLiteral("name")));

    (void)m_source->stations(QStringLiteral(" Rock & 100% Roll "), QStringLiteral("in"));
    QTRY_COMPARE(m_network->requestCount(kSearchPath), 2);
    const QUrlQuery named(m_network->requests.constLast().url);
    QCOMPARE(named.queryItemValue(QStringLiteral("name"), QUrl::FullyDecoded), QStringLiteral("rock & 100% roll"));
    QVERIFY(!named.hasQueryItem(QStringLiteral("countrycode")));
    QCOMPARE(m_network->requestCount(kServersPath), 1);
}

void RadiometaTest::theNextServerIsAskedWhenOneFails()
{
    listServers(R"([{"name":"de1.api.radio-browser.info"},{"name":"fi1.api.radio-browser.info"}])");
    m_network->script(kSearchPath, FakeHttpTransport::failed(FailureKind::Timeout));
    m_network->script(kSearchPath, FakeHttpTransport::ok('[' + stationJson("Example FM", "http://a") + ']'));
    const auto found = m_source->stations({}, {});
    QTRY_VERIFY(found.isFinished());
    QVERIFY(found.result());
    QCOMPARE(titlesOf(found.result().value()), QStringList{QStringLiteral("Example FM")});
    const QString working = m_network->requests.constLast().url.host();

    // The one that worked is the first from now on.
    m_network->script(kSearchPath, FakeHttpTransport::ok("[]"));
    const auto next = m_source->stations(QStringLiteral("x"), {});
    QTRY_VERIFY(next.isFinished());
    QCOMPARE(m_network->requests.constLast().url.host(), working);
}

void RadiometaTest::listsAreKeptForADay()
{
    // Without the list of servers, the name that leads to all of them does.
    m_network->script(kServersPath, FakeHttpTransport::failed(FailureKind::Network));
    m_network->script(kSearchPath, FakeHttpTransport::ok('[' + stationJson("Example FM", "http://a") + ']'));
    const auto first = m_source->stations({}, QStringLiteral("in"));
    QTRY_VERIFY(first.isFinished());
    QCOMPARE(m_network->requests.constLast().url.host(), QString(radiometa::DirectoryServers::DirectoryHost));

    const auto again = m_source->stations({}, QStringLiteral("in"));
    QTRY_VERIFY(again.isFinished());
    QCOMPARE(titlesOf(again.result().value()), QStringList{QStringLiteral("Example FM")});
    QCOMPARE(m_network->requestCount(kSearchPath), 1);
}

void RadiometaTest::aStationPlaysFromItsBroadcaster()
{
    listServers("[]");
    m_network->script(kAddressPath, FakeHttpTransport::ok(R"({"ok":true,"url":"http://radio.example.com/live"})"));
    const auto source = m_source->resolve(station());
    QTRY_VERIFY(source.isFinished());
    QVERIFY(source.result());
    QCOMPARE(source.result().value().url, QUrl(QStringLiteral("http://radio.example.com/live")));
    // Strangers entered the address.
    QCOMPARE(source.result().value().reach, lmp::platform::BroadcastReach::InternetOnly);

    listServers("[]");
    m_network->script(kAddressPath, FakeHttpTransport::ok(R"({"ok":false})"));
    const auto unknown = m_source->resolve(station());
    QTRY_VERIFY(unknown.isFinished());
    QCOMPARE(unknown.result().failure().kind, FailureKind::NotFound);
}

void RadiometaTest::aStationPlaysWhileTheDirectoryIsAway()
{
    listServers("[]");
    m_network->script(kAddressPath, FakeHttpTransport::ok(R"({"url":"http://radio.example.com/live"})"));
    const auto first = m_source->resolve(station());
    QTRY_VERIFY(first.isFinished());

    // Asked every time, as that is how the directory counts listeners.
    listServers("[]");
    m_network->script(kAddressPath, FakeHttpTransport::failed(FailureKind::Network));
    const auto second = m_source->resolve(station());
    QTRY_VERIFY(second.isFinished());
    QCOMPARE(m_network->requestCount(kAddressPath), 2);
    QCOMPARE(second.result().value().url, QUrl(QStringLiteral("http://radio.example.com/live")));
}

void RadiometaTest::otherTracksAreRefused()
{
    Track other = station();
    other.sourceUrl = QStringLiteral("https://radiometa.addon.invalid/stations/..%2Fsearch");
    QVERIFY(!radiometa::isRadiometaStation(other));
    const auto source = m_source->resolve(other);
    QTRY_VERIFY(source.isFinished());
    QCOMPARE(source.result().failure().kind, FailureKind::NotFound);
    QVERIFY(m_network->requests.isEmpty());

    other.sourceUrl = QStringLiteral("https://another.addon.invalid/stations/") + kUuid;
    QVERIFY(!radiometa::isRadiometaStation(other));
    QVERIFY(!radiometa::directoryStationId(other));
    QCOMPARE(radiometa::asAccountStation(other).remoteId, QString());
}

void RadiometaTest::addonsNameTheSameStations()
{
    Track theirs = station();
    theirs.sourceUrl = QStringLiteral("https://another.addon.invalid/stations/st-") + kUuid;
    QVERIFY(!radiometa::isRadiometaStation(theirs));
    QCOMPARE(radiometa::directoryStationId(theirs), std::optional(kUuid));

    listServers("[]");
    m_network->script(kAddressPath, FakeHttpTransport::ok(R"({"url":"http://radio.example.com/live"})"));
    const auto source = m_source->resolve(theirs);
    QTRY_VERIFY(source.isFinished());
    QCOMPARE(source.result().value().url, QUrl(QStringLiteral("http://radio.example.com/live")));

    // A song of the addon that happens to be called the same.
    theirs.sourceUrl = QStringLiteral("https://another.addon.invalid/st-") + kUuid;
    QVERIFY(!radiometa::directoryStationId(theirs));
}

QTEST_GUILESS_MAIN(RadiometaTest)
#include "tst_radiometa.moc"
