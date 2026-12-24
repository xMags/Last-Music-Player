#include <QFuture>
#include <QObject>
#include <QTest>
#include <QUrl>
#include <QUrlQuery>

#include "FakeHttpTransport.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaParser.h"

using lmp::core::FailureKind;
using lmp::core::catalog::ReleaseKind;
using lmp::core::melometa::MelometaClient;
using lmp::test::FakeHttpTransport;
namespace melometa = lmp::core::melometa;

namespace {

const QString kArtistId = QStringLiteral("056e4f3e-d505-4dad-8ec1-d04f521cbb56");

} // namespace

// The requests sent to the free services and the reading of their answers,
// which are shortened copies of real ones.
class MelometaClientTest : public QObject {
    Q_OBJECT

private slots:
    void searchTextIsNeverAFormula();
    void badIdsAreNeverSent();
    void languageGoesInTheHostOnlyWhenPlain();
    void readsSongSearch();
    void leavesOutWeakArtists();
    void artistReleasesAreStudioOnesNewestFirst();
    void readsArtistFacts();
    void albumIsTheEarliestReleaseWithSongs();
    void readsSourcesInTheWantedLanguage();
    void articleMustBeAboutOneThingOnWikipedia();
    void photoNeedsItsLicence();
    void wrongShapesFail();
};

void MelometaClientTest::searchTextIsNeverAFormula()
{
    FakeHttpTransport network;
    MelometaClient client({.musicBrainz = network, .listenBrainz = network, .wikimedia = network, .lrclib = network});
    (void)client.searchArtists(QStringLiteral("AC/DC AND (name:*) & more"));
    QCOMPARE(network.requests.size(), 1);
    const QUrl url = network.requests.constFirst().url;
    QCOMPARE(url.host(), QStringLiteral("musicbrainz.org"));
    QCOMPARE(QUrlQuery(url).queryItemValue(QStringLiteral("query"), QUrl::FullyDecoded),
             QStringLiteral("ac dc and name more"));
}

void MelometaClientTest::badIdsAreNeverSent()
{
    FakeHttpTransport network;
    MelometaClient client({.musicBrainz = network, .listenBrainz = network, .wikimedia = network, .lrclib = network});
    for (const QString& id : {QString(), QStringLiteral("../search"), QStringLiteral("056e4f3e?x=1")}) {
        QVERIFY(!client.artist(id).result());
        QVERIFY(!client.artistReleases(id).result());
        QVERIFY(!client.similarArtists(id).result());
        QVERIFY(!client.release(id).result());
        QVERIFY(!client.releasesOfGroup(id).result());
    }
    QVERIFY(network.requests.isEmpty());
}

void MelometaClientTest::languageGoesInTheHostOnlyWhenPlain()
{
    QVERIFY(melometa::isWikipediaLanguage(u"en"));
    QVERIFY(melometa::isWikipediaLanguage(u"zh-min-nan"));
    QVERIFY(!melometa::isWikipediaLanguage(u"en.example.com/"));
    QVERIFY(!melometa::isWikipediaLanguage(u"e"));
    QVERIFY(!melometa::isWikipediaLanguage(u"-en"));
}

void MelometaClientTest::readsSongSearch()
{
    const auto songs = melometa::parseSongSearch(R"json([
        {"recording_name": "Get Lucky", "recording_mbid": "a4a9b3e7-0000-4000-8000-000000000001",
         "release_name": "Random Access Memories", "release_mbid": "b4a9b3e7-0000-4000-8000-000000000002",
         "artist_credit_name": "Daft Punk", "artist_credit_id": 5},
        {"recording_name": "No id", "recording_mbid": "nope", "artist_credit_name": "X"}])json");
    QVERIFY(songs);
    QCOMPARE(songs.value().size(), 1);
    const lmp::core::Track& song = songs.value().constFirst();
    QCOMPARE(song.title, QStringLiteral("Get Lucky"));
    QCOMPARE(song.album, QStringLiteral("Random Access Memories"));
    QVERIFY(song.isRemote());
    QCOMPARE(song.sourceUrl, QStringLiteral("https://musicbrainz.org/recording/a4a9b3e7-0000-4000-8000-000000000001"));
    QVERIFY(song.artworkUrl.contains(QStringLiteral("b4a9b3e7-0000-4000-8000-000000000002")));
}

void MelometaClientTest::leavesOutWeakArtists()
{
    const auto artists = melometa::parseArtistSearch(R"json({"artists": [
        {"id": "056e4f3e-d505-4dad-8ec1-d04f521cbb56", "name": "Daft Punk", "score": 100},
        {"id": "156e4f3e-d505-4dad-8ec1-d04f521cbb56", "name": "Punk Daughters", "score": 41}]})json");
    QVERIFY(artists);
    QCOMPARE(artists.value().size(), 1);
    QVERIFY(artists.value().constFirst().artistTarget.has_value());
    QCOMPARE(artists.value().constFirst().artistTarget->identity.catalogId, kArtistId);
}

void MelometaClientTest::artistReleasesAreStudioOnesNewestFirst()
{
    const auto releases = melometa::parseArtistReleases(R"json({"release-groups": [
        {"id": "00000000-0000-4000-8000-000000000001", "title": "Homework", "primary-type": "Album",
         "secondary-types": [], "first-release-date": "1997-01-20"},
        {"id": "00000000-0000-4000-8000-000000000002", "title": "Alive 1997", "primary-type": "Album",
         "secondary-types": ["Live"], "first-release-date": "2001-10-01"},
        {"id": "00000000-0000-4000-8000-000000000003", "title": "Undated", "primary-type": "EP",
         "secondary-types": [], "first-release-date": ""},
        {"id": "00000000-0000-4000-8000-000000000004", "title": "Get Lucky", "primary-type": "Single",
         "secondary-types": [], "first-release-date": "2013-04-19"}]})json");
    QVERIFY(releases);
    QStringList titles;
    for (const melometa::ReleaseGroup& group : releases.value()) {
        titles.append(group.title);
    }
    QCOMPARE(titles, QStringList({QStringLiteral("Get Lucky"), QStringLiteral("Homework"), QStringLiteral("Undated")}));
    QCOMPARE(releases.value().constFirst().kind, ReleaseKind::Single);
}

void MelometaClientTest::readsArtistFacts()
{
    const auto facts = melometa::parseArtistFacts(R"json({
        "id": "056e4f3e-d505-4dad-8ec1-d04f521cbb56", "name": "Daft Punk",
        "genres": [{"name": "house", "count": 9}, {"name": "electronic", "count": 20}],
        "relations": [
            {"type": "social", "url": {"resource": "https://example.test/wiki/Q1"}},
            {"type": "wikidata", "url": {"resource": "https://www.wikidata.org/wiki/Q185828"}}]})json");
    QVERIFY(facts);
    QCOMPARE(facts.value().wikidataId, QStringLiteral("Q185828"));
    QCOMPARE(facts.value().genres, QStringList({QStringLiteral("Electronic"), QStringLiteral("House")}));
}

void MelometaClientTest::albumIsTheEarliestReleaseWithSongs()
{
    const auto album = melometa::parseReleasesOfGroup(R"json({"releases": [
        {"id": "00000000-0000-4000-8000-000000000001", "title": "Album (deluxe)", "date": "2014-01-01",
         "media": [{"tracks": [{"title": "A", "recording": {"id": "10000000-0000-4000-8000-000000000001"}}]}]},
        {"id": "00000000-0000-4000-8000-000000000002", "title": "Empty", "date": "2012-01-01", "media": []},
        {"id": "00000000-0000-4000-8000-000000000003", "title": "Album", "date": "2013-05-17",
         "artist-credit": [{"name": "Daft Punk", "joinphrase": "",
                            "artist": {"id": "056e4f3e-d505-4dad-8ec1-d04f521cbb56"}}],
         "release-group": {"id": "20000000-0000-4000-8000-000000000001", "title": "Album",
                           "primary-type": "Album", "first-release-date": "2013-05-17"},
         "media": [
            {"tracks": [{"title": "One", "length": 61000,
                         "recording": {"id": "10000000-0000-4000-8000-000000000001"}}]},
            {"tracks": [{"title": "Two", "length": null,
                         "recording": {"id": "10000000-0000-4000-8000-000000000002", "length": 125000,
                            "artist-credit": [
                                {"name": "Daft Punk", "joinphrase": " feat. ",
                                 "artist": {"id": "056e4f3e-d505-4dad-8ec1-d04f521cbb56"}},
                                {"name": "Pharrell Williams", "joinphrase": "", "artist": {}}]}}]}]}]})json");
    QVERIFY(album);
    QCOMPARE(album.value().item.title, QStringLiteral("Album"));
    QCOMPARE(album.value().item.subtitle, QStringLiteral("Daft Punk"));
    QCOMPARE(album.value().tracks.size(), 2);
    QCOMPARE(album.value().tracks.at(0).durationText, QStringLiteral("1:01"));
    QCOMPARE(album.value().tracks.at(0).artist, QStringLiteral("Daft Punk"));
    QCOMPARE(album.value().tracks.at(1).durationSeconds, 125.0);
    QCOMPARE(album.value().tracks.at(1).artist, QStringLiteral("Daft Punk feat. Pharrell Williams"));
    QCOMPARE(album.value().tracks.at(1).artistCatalogId, kArtistId);

    const auto none = melometa::parseReleasesOfGroup(R"json({"releases": []})json");
    QVERIFY(!none);
    QCOMPARE(none.failure().kind, FailureKind::NotFound);
}

void MelometaClientTest::readsSourcesInTheWantedLanguage()
{
    const QByteArray payload = R"json({"entities": {"Q185828": {
        "claims": {"P18": [{"mainsnak": {"datavalue": {"value": "Daft Punk in 2013.jpg"}}}]},
        "sitelinks": {"enwiki": {"title": "Daft Punk"}, "dewiki": {"title": "Daft Punk (Duo)"}}}}})json";
    const auto german = melometa::parseArtistSources(payload, QStringLiteral("Q185828"),
                                                     {QStringLiteral("de"), QStringLiteral("en")});
    QVERIFY(german);
    QCOMPARE(german.value().photoFile, QStringLiteral("Daft Punk in 2013.jpg"));
    QCOMPARE(german.value().articleTitle, QStringLiteral("Daft Punk (Duo)"));
    const auto fallback = melometa::parseArtistSources(payload, QStringLiteral("Q185828"),
                                                       {QStringLiteral("hi"), QStringLiteral("en")});
    QVERIFY(fallback);
    QCOMPARE(fallback.value().articleLanguage, QStringLiteral("en"));
}

void MelometaClientTest::articleMustBeAboutOneThingOnWikipedia()
{
    const QByteArray page = R"json({"type": "standard", "extract": "Daft Punk were a duo.",
        "content_urls": {"desktop": {"page": "https://en.wikipedia.org/wiki/Daft_Punk"}}})json";
    QVERIFY(melometa::parseArticle(page));
    QVERIFY(!melometa::parseArticle(QByteArray(page).replace("standard", "disambiguation")));
    QVERIFY(!melometa::parseArticle(QByteArray(page).replace("en.wikipedia.org", "wikipedia.example.test")));
    QVERIFY(!melometa::parseArticle(QByteArray(page).replace("https:", "javascript:")));
}

void MelometaClientTest::photoNeedsItsLicence()
{
    const QByteArray answer = R"json({"query": {"pages": {"144852275": {"imageinfo": [{
        "thumburl": "https://thumb.wikimedia.org/a/500px-Daft_Punk.jpg?utm_source=x",
        "extmetadata": {"Artist": {"value": "<a href=\"//x\">Sony &amp; Music</a>"},
                        "LicenseShortName": {"value": "CC BY 3.0"}}}]}}}})json";
    const auto photo = melometa::parsePhoto(answer);
    QVERIFY(photo);
    QCOMPARE(photo.value().url, QStringLiteral("https://thumb.wikimedia.org/a/500px-Daft_Punk.jpg"));
    QCOMPARE(photo.value().author, QStringLiteral("Sony & Music"));
    QCOMPARE(photo.value().license, QStringLiteral("CC BY 3.0"));
    QVERIFY(!melometa::parsePhoto(QByteArray(answer).replace("LicenseShortName", "Other")));
    QVERIFY(!melometa::parsePhoto(R"json({"query": {"pages": {"-1": {"missing": ""}}}})json"));
}

void MelometaClientTest::wrongShapesFail()
{
    for (const QByteArray& payload : {QByteArray(), QByteArray("<html>"), QByteArray("7"), QByteArray("{\"a\":[]}")}) {
        QVERIFY(!melometa::parseSongSearch(payload));
        QVERIFY(!melometa::parseArtistSearch(payload));
        QVERIFY(!melometa::parseAlbumSearch(payload));
        QVERIFY(!melometa::parseArtistReleases(payload));
        QVERIFY(!melometa::parseArtistFacts(payload));
        QVERIFY(!melometa::parseRelease(payload));
        QVERIFY(!melometa::parseReleasesOfGroup(payload));
        QVERIFY(!melometa::parseSimilarArtists(payload, 5));
        QVERIFY(!melometa::parseArtistSources(payload, QStringLiteral("Q1"), {}));
        QVERIFY(!melometa::parseArticle(payload));
        QVERIFY(!melometa::parsePhoto(payload));
    }
}

QTEST_GUILESS_MAIN(MelometaClientTest)
#include "tst_melometa_client.moc"
