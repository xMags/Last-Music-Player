#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

#include <memory>

#include "FakeHttpTransport.h"
#include "SongListFixture.h"
#include "core/melometa/MelometaAlbums.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/SongListStore.h"

using lmp::core::AlbumLookup;
using lmp::core::FailureKind;
using lmp::test::FakeHttpTransport;
using lmp::test::fixtureId;
namespace melometa = lmp::core::melometa;

namespace {

const QString kAlbumSearch = QStringLiteral("/ws/2/release-group");
const QString kSongSearch = QStringLiteral("/recording-search/json");

struct Release {
    QString title;
    QString artist;
    QString type = QStringLiteral("Album");
};

// MusicBrainz's answer; the id of a release is fixtureId(title + type).
[[nodiscard]] FakeHttpTransport::Outcome releases(const QList<Release>& entries)
{
    QStringList list;
    for (const Release& entry : entries) {
        list.append(QStringLiteral(R"({"id":"%1","title":"%2","primary-type":"%3","score":100,)"
                                   R"("artist-credit":[{"name":"%4","artist":{"id":"%5","name":"%4"}}]})")
                        .arg(fixtureId(entry.title + entry.type), entry.title, entry.type, entry.artist,
                             fixtureId(entry.artist)));
    }
    return FakeHttpTransport::ok(
        QStringLiteral(R"({"release-groups":[%1]})").arg(list.join(QLatin1Char(','))).toUtf8());
}

// ListenBrainz's answer: one song by Ola Berg, listed on each of these albums.
[[nodiscard]] FakeHttpTransport::Outcome song(const QString& title, const QStringList& albums)
{
    QStringList list;
    for (const QString& album : albums) {
        list.append(QStringLiteral(R"({"recording_mbid":"%1","recording_name":"%2","artist_credit_name":"Ola Berg",)"
                                   R"("release_mbid":"%3","release_name":"%4"})")
                        .arg(fixtureId(title + album), title, fixtureId(album), album));
    }
    return FakeHttpTransport::ok(QStringLiteral("[%1]").arg(list.join(QLatin1Char(','))).toUtf8());
}

[[nodiscard]] FakeHttpTransport::Outcome noSongs()
{
    return FakeHttpTransport::ok(QByteArrayLiteral("[]"));
}

[[nodiscard]] AlbumLookup album(const QString& artist, const QString& name)
{
    return {.artist = artist, .album = name, .title = QStringLiteral("Any Song")};
}

} // namespace

// Which album a music file is taken to be from, and when none is certain.
class MelometaAlbumsTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void theListOnThisPcAnswersWithoutTheNetwork();
    void aSongWithoutAnAlbumTakesTheOneItIsKnownFrom();
    void editionsOfAnAlbumAreTheSameAlbum_data();
    void editionsOfAnAlbumAreTheSameAlbum();
    void otherAlbumsAreRefused_data();
    void otherAlbumsAreRefused();
    void theAlbumIsPreferredToItsSingle();
    void anAlbumCreditedToOthersIsFoundThroughItsSong();
    void anotherVersionOfTheSongIsRefused();
    void aSongOnSeveralAlbumsIsLeftAlone();
    void failuresAreNotTakenForAMissingAlbum();

private:
    [[nodiscard]] melometa::MelometaAlbums::Outcome find(const AlbumLookup& wanted);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<melometa::SongListStore> m_list;
    std::unique_ptr<melometa::MelometaClient> m_client;
    std::unique_ptr<melometa::MelometaAlbums> m_albums;
};

void MelometaAlbumsTest::init()
{
    m_albums.reset();
    m_list.reset();
    m_folder = std::make_unique<QTemporaryDir>();
    QFile file(m_folder->filePath(QStringLiteral("songs")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::packedSongList({
        {QStringLiteral("Sunrise"), QStringLiteral("Mira Sol"), QStringLiteral("Daylight"), 900},
        {QStringLiteral("Harbour"), QStringLiteral("Tide & Co"), QStringLiteral("Low Water"), 500},
    }));
    file.close();

    m_network = std::make_unique<FakeHttpTransport>();
    m_list = std::make_unique<melometa::SongListStore>(file.fileName());
    m_client = std::make_unique<melometa::MelometaClient>(melometa::MelometaClient::Transports{
        .musicBrainz = *m_network, .listenBrainz = *m_network, .wikimedia = *m_network, .lrclib = *m_network});
    m_albums = std::make_unique<melometa::MelometaAlbums>(*m_list, *m_client);
}

melometa::MelometaAlbums::Outcome MelometaAlbumsTest::find(const AlbumLookup& wanted)
{
    QFuture<melometa::MelometaAlbums::Outcome> future = m_albums->find(wanted);
    if (!QTest::qWaitFor([&future]() { return future.isFinished(); })) {
        return lmp::core::Failure::of(FailureKind::Timeout, QStringLiteral("the test's answers ran out"));
    }
    return future.result();
}

void MelometaAlbumsTest::theListOnThisPcAnswersWithoutTheNetwork()
{
    const auto found = find(album(QStringLiteral("Mira Sol feat. Tide"), QStringLiteral("Daylight (Deluxe Edition)")));

    QVERIFY(found);
    QCOMPARE(found.value().title, QStringLiteral("Daylight"));
    QVERIFY(found.value().coverUrl.contains(fixtureId(QStringLiteral("Daylight"))));
    QVERIFY(m_network->requests.isEmpty());
}

void MelometaAlbumsTest::aSongWithoutAnAlbumTakesTheOneItIsKnownFrom()
{
    const auto found = find({.artist = QStringLiteral("Mira Sol"), .album = {}, .title = QStringLiteral("Sunrise")});

    QVERIFY(found);
    QCOMPARE(found.value().title, QStringLiteral("Daylight"));
    QVERIFY(m_network->requests.isEmpty());
}

void MelometaAlbumsTest::editionsOfAnAlbumAreTheSameAlbum_data()
{
    QTest::addColumn<QString>("onFile");
    QTest::newRow("same name") << QStringLiteral("Night Trains");
    QTest::newRow("case and marks") << QStringLiteral("NIGHT  TRAINS!");
    QTest::newRow("remaster") << QStringLiteral("Night Trains [2011 Remaster]");
    QTest::newRow("trailing remaster") << QStringLiteral("Night Trains - Remastered 2011");
    QTest::newRow("bonus tracks") << QStringLiteral("Night Trains (Bonus Track Version)");
    QTest::newRow("soundtrack") << QStringLiteral("Night Trains (Original Motion Picture Soundtrack)");
}

void MelometaAlbumsTest::editionsOfAnAlbumAreTheSameAlbum()
{
    QFETCH(const QString, onFile);
    m_network->script(kAlbumSearch, releases({{QStringLiteral("Night Trains"), QStringLiteral("Ola Berg")}}));

    const auto found = find(album(QStringLiteral("Ola Berg"), onFile));

    QVERIFY(found);
    QVERIFY(found.value().coverUrl.contains(fixtureId(QStringLiteral("Night TrainsAlbum"))));
    const QString query = QUrlQuery(m_network->requests.first().url).queryItemValue(QStringLiteral("query"),
                                                                                    QUrl::FullyDecoded);
    QVERIFY2(query.startsWith(QStringLiteral("releasegroup:\"")) && query.endsWith(QStringLiteral("artist:\"Ola Berg\"")),
             qPrintable(query));
}

void MelometaAlbumsTest::otherAlbumsAreRefused_data()
{
    QTest::addColumn<QString>("onFile");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("artist");
    const QString ola = QStringLiteral("Ola Berg");
    QTest::newRow("recorded again") << QStringLiteral("Night Trains (Ola's Version)") << QStringLiteral("Night Trains")
                                    << ola;
    QTest::newRow("live") << QStringLiteral("Night Trains (Live)") << QStringLiteral("Night Trains") << ola;
    QTest::newRow("second volume") << QStringLiteral("Night Trains") << QStringLiteral("Night Trains 2") << ola;
    QTest::newRow("one word shared") << QStringLiteral("Greatest Hits") << QStringLiteral("Greatest Hits")
                                     << QStringLiteral("Ola Lind");
}

void MelometaAlbumsTest::otherAlbumsAreRefused()
{
    QFETCH(const QString, onFile);
    QFETCH(const QString, title);
    QFETCH(const QString, artist);
    m_network->script(kAlbumSearch, releases({{title, artist}}));
    m_network->script(kSongSearch, noSongs());

    const auto found = find(album(QStringLiteral("Ola Berg"), onFile));

    QVERIFY(!found);
    QCOMPARE(found.failure().kind, FailureKind::NotFound);
}

void MelometaAlbumsTest::theAlbumIsPreferredToItsSingle()
{
    const QString name = QStringLiteral("First Snow");
    const QString artist = QStringLiteral("Ola Berg");
    const QString single = QStringLiteral("Single");
    const auto both = [&]() { return releases({{name, artist, single}, {name, artist}}); };
    m_network->script(kAlbumSearch, both());
    m_network->script(kAlbumSearch, both());

    const auto fromAlbum = find(album(artist, name));
    const auto fromSingle = find(album(artist, name + QStringLiteral(" - Single")));

    QVERIFY(fromAlbum && fromSingle);
    QVERIFY(fromAlbum.value().coverUrl.contains(fixtureId(name + QStringLiteral("Album"))));
    QVERIFY(fromSingle.value().coverUrl.contains(fixtureId(name + single)));
}

void MelometaAlbumsTest::anAlbumCreditedToOthersIsFoundThroughItsSong()
{
    const QString film = QStringLiteral("Monsoon Road");
    m_network->script(kAlbumSearch, releases({{film, QStringLiteral("Various Artists")}}));
    m_network->script(kSongSearch, song(QStringLiteral("Any Song"), {QStringLiteral("Best of 2009"), film}));

    const auto found = find(album(QStringLiteral("Ola Berg"), film));

    QVERIFY(found);
    QVERIFY(found.value().coverUrl.contains(fixtureId(film)));
}

void MelometaAlbumsTest::anotherVersionOfTheSongIsRefused()
{
    m_network->script(kSongSearch, song(QStringLiteral("Lanterns (Live)"), {QStringLiteral("On Stage")}));

    const auto found = find({.artist = QStringLiteral("Ola Berg"), .album = {}, .title = QStringLiteral("Lanterns")});

    QVERIFY(!found);
    QCOMPARE(found.failure().kind, FailureKind::NotFound);
}

void MelometaAlbumsTest::aSongOnSeveralAlbumsIsLeftAlone()
{
    const QString title = QStringLiteral("Lanterns");
    const QString album = QStringLiteral("Night Trains");
    const AlbumLookup wanted{.artist = QStringLiteral("Ola Berg"), .album = {}, .title = title};
    m_network->script(kSongSearch, song(title, {album, QStringLiteral("Best of 2009")}));
    m_network->script(kSongSearch, song(title, {album, album + QStringLiteral(" (Deluxe Edition)")}));

    const auto severalAlbums = find(wanted);
    const auto oneAlbum = find(wanted);

    QVERIFY(!severalAlbums);
    QCOMPARE(severalAlbums.failure().kind, FailureKind::NotFound);
    QVERIFY(oneAlbum);
    QCOMPARE(oneAlbum.value().title, album);
}

void MelometaAlbumsTest::failuresAreNotTakenForAMissingAlbum()
{
    m_network->script(kAlbumSearch, FakeHttpTransport::failed(FailureKind::RateLimited, 503));

    const auto found = find(album(QStringLiteral("Ola Berg"), QStringLiteral("Night Trains")));

    QVERIFY(!found);
    QCOMPARE(found.failure().kind, FailureKind::RateLimited);
}

QTEST_GUILESS_MAIN(MelometaAlbumsTest)
#include "tst_melometa_albums.moc"
