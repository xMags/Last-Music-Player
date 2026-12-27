#include <QTest>

#include "core/addon/AddonAnswers.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonSongIdentity.h"

using lmp::core::Track;
using lmp::core::addon::AddonHost;
using lmp::core::addon::AddonItemIdentity;
using lmp::core::addon::AddonItemKind;
using lmp::core::addon::AddonSkip;
using lmp::core::addon::AddonSongKind;
using lmp::core::catalog::CatalogItem;
using lmp::core::catalog::ReleaseKind;
using lmp::core::catalog::ResourceType;
namespace addon = lmp::core::addon;

namespace {

const AddonHost kHost{QStringLiteral("addon-1"), QStringLiteral("https://addon.example.test")};

const QByteArray kSong = R"({"id":"s/1","title":"Blue Sky","artists":["One","Two"],"artistId":"a1","album":"Sky",
    "albumId":"b1","durationMs":213000,"artworkUrl":"https://addon.example.test/s1.jpg"})";
const QByteArray kAlbum = R"({"id":"b1","title":"Sky","artists":["One"],"kind":"single","year":2026})";
const QByteArray kArtist = R"({"id":"a1","name":"One"})";
const QByteArray kPlaylist = R"({"id":"p1","title":"Calm","owner":"Somebody","songCount":40})";
const QByteArray kPodcast = R"({"id":"c1","title":"Talk","author":"Host"})";

} // namespace

// What the app reads from an addon's answers.
class AddonAnswersTest : public QObject {
    Q_OBJECT

private slots:
    void readsASearch();
    void theTopResultIsTheFirstOfItsList_data();
    void theTopResultIsTheFirstOfItsList();
    void aSearchWithoutAnythingIsEmpty();
    void otherAnswersAreNoSearch();
    void readsAnArtistsPage();
    void readsLists();
    void readsAPodcast();
    void readsStations();
    void readsMoods();
    void readsLyrics();
    void readsSkips();
    void identitiesLastWithAnyId();
};

void AddonAnswersTest::readsASearch()
{
    const auto findings = addon::parseSearch(R"({"top":"songs","songs":[)" + kSong + R"(],"videos":[)" + kSong
                                                 + R"(],"albums":[)" + kAlbum + R"(],"artists":[)" + kArtist
                                                 + R"(],"playlists":[)" + kPlaylist + R"(],"podcasts":[)" + kPodcast + "]}",
                                             kHost);
    QVERIFY(findings);
    QVERIFY(!findings->isEmpty());

    const Track song = findings->found.songs.first();
    QCOMPARE(song.artist, QStringLiteral("One, Two"));
    QCOMPARE(song.durationSeconds, 213.0);
    QCOMPARE(song.artistCatalogId, QStringLiteral("a1"));
    QCOMPARE(song.albumCatalogId, QStringLiteral("b1"));
    QCOMPARE(findings->found.videos.size(), 1);

    const CatalogItem album = findings->found.albums.first();
    QCOMPARE(album.type, ResourceType::Album);
    QCOMPARE(album.releaseKind, ReleaseKind::Single);
    QCOMPARE(album.releaseDate, QStringLiteral("2026"));
    QCOMPARE(findings->found.playlists.first().trackCount, 40);
    QCOMPARE(findings->found.podcasts.first().title, QStringLiteral("Talk"));
}

void AddonAnswersTest::theTopResultIsTheFirstOfItsList_data()
{
    QTest::addColumn<QByteArray>("top");
    QTest::addColumn<QString>("kind");
    QTest::newRow("a song") << QByteArrayLiteral("songs") << QStringLiteral("song");
    QTest::newRow("an artist") << QByteArrayLiteral("artists") << QStringLiteral("artist");
    QTest::newRow("a playlist") << QByteArrayLiteral("playlists") << QStringLiteral("playlist");
    QTest::newRow("a video") << QByteArrayLiteral("videos") << QStringLiteral("song");
    QTest::newRow("an empty list") << QByteArrayLiteral("albums") << QStringLiteral("song");
    QTest::newRow("unknown") << QByteArrayLiteral("books") << QStringLiteral("song");
    QTest::newRow("nothing") << QByteArray() << QStringLiteral("song");
}

void AddonAnswersTest::theTopResultIsTheFirstOfItsList()
{
    QFETCH(const QByteArray, top);
    QFETCH(const QString, kind);
    const auto findings = addon::parseSearch(R"({"top":")" + top + R"(","songs":[)" + kSong + R"(],"artists":[)" + kArtist
                                                 + R"(],"playlists":[)" + kPlaylist + "]}",
                                             kHost);
    QCOMPARE(findings->found.topKind, kind);
    QCOMPARE(findings->found.topSongIndex, kind == QLatin1StringView("song") ? 0 : -1);
    QCOMPARE(findings->found.topItem.has_value(), !kind.isEmpty() && kind != QLatin1StringView("song"));
}

void AddonAnswersTest::aSearchWithoutAnythingIsEmpty()
{
    const auto findings = addon::parseSearch(R"({"top":"","songs":[]})", kHost);
    QVERIFY(findings);
    QVERIFY(findings->isEmpty());
}

void AddonAnswersTest::otherAnswersAreNoSearch()
{
    for (const QByteArray& body : {QByteArray(), QByteArray("<html></html>"), QByteArray("[]"), QByteArray("{}"),
                                   QByteArray(R"({"songs":{}})")}) {
        QVERIFY(!addon::parseSearch(body, kHost));
        QVERIFY(!addon::parseSongList(body, kHost));
        QVERIFY(!addon::parseArtistPage(body, kHost));
        QVERIFY(!addon::parsePlaylistPage(body, kHost));
        QVERIFY(!addon::parsePodcasts(body, kHost));
        QVERIFY(!addon::parseStations(body, kHost));
        QVERIFY(!addon::parseMoods(body));
        QVERIFY(!addon::parseMoodPage(body, kHost));
        QVERIFY(!addon::parseLyricsText(body));
        QVERIFY(!addon::parseSkips(body));
    }
}

void AddonAnswersTest::readsAnArtistsPage()
{
    const auto page = addon::parseArtistPage(
        R"({"id":"a1","name":"One","description":"Line one\nLine two","songs":[)" + kSong + R"(],"albums":[],"singles":[)"
            + kAlbum + R"(],"similarArtists":[)" + kArtist + "]}",
        kHost);
    QVERIFY(page);
    QCOMPARE(page->item.title, QStringLiteral("One"));
    QCOMPARE(page->item.description, QStringLiteral("Line one\nLine two"));
    QStringList sections;
    for (const lmp::core::catalog::Shelf& section : page->sections) {
        sections.append(section.id);
    }
    // Sections without entries are left out.
    QCOMPARE(sections, QStringList({QStringLiteral("top-songs"), QStringLiteral("singles"), QStringLiteral("similar-artists")}));
}

void AddonAnswersTest::readsLists()
{
    const auto album = addon::parseAlbumPage(
        R"({"id":"b1","title":"Sky","artists":["One"],"songs":[)" + kSong + "," + kSong + "]}", kHost);
    QVERIFY(album);
    // The same song twice is once in the list.
    QCOMPARE(album->tracks.size(), 1);
    const auto playlist = addon::parsePlaylistPage(R"({"id":"p1","title":"Calm","songs":[]})", kHost);
    QVERIFY(playlist);
    QCOMPARE(playlist->item.type, ResourceType::Playlist);
    QVERIFY(!addon::parsePlaylistPage(R"({"title":"No id","songs":[]})", kHost));
}

void AddonAnswersTest::readsAPodcast()
{
    const auto show = addon::parsePodcastPage(
        R"({"id":"c1","title":"Talk","author":"Host","episodes":[{"id":"e1","title":"First","podcast":"Talk",
            "publishedOn":"2026-12-01T10:00:00Z","durationMs":5400000}]})",
        kHost);
    QVERIFY(show);
    QCOMPARE(show->item.subtitle, QStringLiteral("Host"));
    const Track episode = show->tracks.first();
    QVERIFY(addon::isEpisode(episode));
    QCOMPARE(episode.artist, QStringLiteral("Talk"));
    QCOMPARE(episode.durationText, QStringLiteral("1:30:00"));
    QCOMPARE(episode.dateAdded, QStringLiteral("2026-12-01"));
}

void AddonAnswersTest::readsStations()
{
    const auto stations = addon::parseStations(
        R"({"stations":[{"id":"st-1","name":"Radio One","country":"India","tags":["pop","news"]},{"id":"st-2"},{"id":"st-3","name":"Radio Three","country":"India","languages":["tamil"]},{"id":"st-4","name":"Radio Four","country":"IN"}]})", kHost);
    QVERIFY(stations);
    QCOMPARE(stations->size(), 3);
    QVERIFY(addon::isStation(stations->first()));
    QCOMPARE(stations->at(1).artist, QStringLiteral("Tamil"));
    QCOMPARE(stations->at(2).artist, QStringLiteral("India"));
    QCOMPARE(stations->first().artist, QStringLiteral("Pop, News"));
    QCOMPARE(stations->first().durationSeconds, 0.0);
}

void AddonAnswersTest::readsMoods()
{
    const auto moods = addon::parseMoods(
        R"({"moods":[{"id":"chill","title":"Chill","color":"#12AB34"},{"id":"odd","title":"Odd","color":"red"},{"id":"x"}]})");
    QVERIFY(moods);
    QCOMPARE(moods->moods.size(), 2);
    QCOMPARE(moods->moods.first().color, QStringLiteral("#12AB34"));
    QVERIFY(moods->moods.last().color.isEmpty());

    const auto page = addon::parseMoodPage(
        R"({"title":"Chill","rows":[{"title":"Calm","playlists":[)" + kPlaylist + R"(]},{"title":"None","playlists":[]}]})",
        kHost);
    QVERIFY(page);
    QCOMPARE(page->rows.size(), 1);
}

void AddonAnswersTest::readsLyrics()
{
    const auto lyrics = addon::parseLyricsText(R"({"text":" One\n\nTwo ","source":"Somebody"})");
    QVERIFY(lyrics);
    QCOMPARE(lyrics->text, QStringLiteral("One\n\nTwo"));
    QCOMPARE(lyrics->source, QStringLiteral("Somebody"));
    QVERIFY(!addon::parseLyricsText(R"({"text":"  "})"));
}

void AddonAnswersTest::readsSkips()
{
    const auto skips = addon::parseSkips(
        R"({"skips":[{"startMs":90000,"endMs":95000},{"startMs":0,"endMs":8000},{"startMs":7000,"endMs":9000},
            {"startMs":5,"endMs":5},{"startMs":-3,"endMs":4},{"endMs":4}]})");
    QVERIFY(skips);
    QCOMPARE(*skips, QList<AddonSkip>({{0, 9000}, {90000, 95000}}));
    QVERIFY(addon::parseSkips(R"({"skips":[]})")->isEmpty());
}

void AddonAnswersTest::identitiesLastWithAnyId()
{
    const AddonItemIdentity album{QStringLiteral("addon-1"), AddonItemKind::Album, QStringLiteral("b/1?x=y&z#ü")};
    QCOMPARE(addon::addonItemIdentity(addon::addonPageIdentity(album, QStringLiteral("Sky"))), std::optional(album));

    // Only the addon's own links say which song it is.
    Track song;
    song.sourceUrl = QStringLiteral("https://a/b.addon.invalid/s");
    QVERIFY(!addon::isAddonSong(song));
    song.sourceUrl = addon::addonSongSourceUrl({QStringLiteral("addon-1"), QStringLiteral("s/1"), AddonSongKind::Episode});
    QVERIFY(addon::isEpisode(song));
    QCOMPARE(addon::addonSongIdentity(song)->songId, QStringLiteral("s/1"));
    QVERIFY(!addon::addonItemOfUrl(song.sourceUrl));
}

QTEST_GUILESS_MAIN(AddonAnswersTest)
#include "tst_addon_answers.moc"
