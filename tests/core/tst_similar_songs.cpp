#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include "FakeHttpTransport.h"
#include "SongListFixture.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/SimilarSongs.h"
#include "core/melometa/SongListStore.h"

using lmp::core::FailureKind;
using lmp::core::Track;
using lmp::test::FakeHttpTransport;
namespace melometa = lmp::core::melometa;

namespace {

const QString kSimilar = QStringLiteral("/similar-artists/json");
const QString kFan = QStringLiteral("Mira Sol");

[[nodiscard]] Track songBy(const QString& artist)
{
    Track track;
    track.artist = artist;
    return track;
}

[[nodiscard]] QString bandName(int number)
{
    return QStringLiteral("Band %1").arg(number);
}

// The service's answer: bands 1 to `count`.
[[nodiscard]] QByteArray bands(int count)
{
    QStringList entries;
    for (int number = 1; number <= count; ++number) {
        entries.append(QStringLiteral(R"({"artist_mbid":"%1","name":"%2"})")
                           .arg(lmp::test::fixtureId(bandName(number)), bandName(number)));
    }
    return QStringLiteral("[%1]").arg(entries.join(QLatin1Char(','))).toUtf8();
}

} // namespace

// "Because you like ...": songs by artists like the listener's own.
class SimilarSongsTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void favouritesStartWithTheMostLiked();
    void findsEachArtistsBestKnownSong();
    void movesOnWhenAnArtistHasFewAlikes();
    void staysEmptyWithoutFavourites();
    void asksAgainAfterAFailure();
    void asksAgainOnceTheSongListIsAnother();
    void clearingDropsALateAnswer();

private:
    void answerWhenAsked(const FakeHttpTransport::Outcome& outcome);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<melometa::SongListStore> m_list;
    std::unique_ptr<melometa::MelometaClient> m_client;
    std::unique_ptr<melometa::SimilarSongs> m_similar;
};

void SimilarSongsTest::init()
{
    m_similar.reset();
    QList<lmp::test::FixtureSong> songs{{QStringLiteral("Sunrise"), kFan, {}, 900},
                                        {QStringLiteral("Dusk"), QStringLiteral("Asha Rao"), {}, 800}};
    for (int number = 1; number <= 6; ++number) {
        songs.append({QStringLiteral("Hit %1").arg(number), bandName(number), {}, 500});
        songs.append({QStringLiteral("Rarity %1").arg(number), bandName(number), {}, 50});
    }
    m_folder = std::make_unique<QTemporaryDir>();
    QFile file(m_folder->filePath(QStringLiteral("songs.bin")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::packedSongList(songs));
    file.close();

    m_network = std::make_unique<FakeHttpTransport>();
    m_list = std::make_unique<melometa::SongListStore>(file.fileName());
    m_client = std::make_unique<melometa::MelometaClient>(melometa::MelometaClient::Transports{
        .musicBrainz = *m_network, .listenBrainz = *m_network, .wikimedia = *m_network, .lrclib = *m_network});
    m_similar = std::make_unique<melometa::SimilarSongs>(*m_list, *m_client);
}

void SimilarSongsTest::answerWhenAsked(const FakeHttpTransport::Outcome& outcome)
{
    QTRY_COMPARE(m_network->waitingCount(kSimilar), 1);
    QVERIFY(m_network->answer(kSimilar, outcome));
}

void SimilarSongsTest::favouritesStartWithTheMostLiked()
{
    const QList<Track> liked{songBy(QStringLiteral("Asha Rao")), songBy(QStringLiteral("Mira Sol feat. Asha Rao")),
                             songBy(QStringLiteral("mira sol"))};
    const QList<Track> played{songBy(QStringLiteral("Earth, Wind & Fire")), songBy(QStringLiteral("Asha Rao")),
                              songBy(QString())};
    QCOMPARE(melometa::favouriteArtists(liked, played),
             (QStringList{kFan, QStringLiteral("Asha Rao"), QStringLiteral("Earth, Wind & Fire")}));
}

void SimilarSongsTest::findsEachArtistsBestKnownSong()
{
    m_similar->find({kFan});
    answerWhenAsked(FakeHttpTransport::ok(bands(6)));
    QTRY_COMPARE(m_similar->shelf().items.size(), 6);
    QCOMPARE(m_similar->shelf().title, QStringLiteral("Because you like Mira Sol"));
    QCOMPARE(m_similar->shelf().items.first().title, QStringLiteral("Hit 1"));

    // Nothing new to ask.
    m_similar->find({kFan});
    QTest::qWait(20);
    QCOMPARE(m_network->requestCount(kSimilar), 1);
}

void SimilarSongsTest::movesOnWhenAnArtistHasFewAlikes()
{
    m_similar->find({QStringLiteral("Unlisted"), QStringLiteral("Asha Rao"), kFan});
    answerWhenAsked(FakeHttpTransport::ok("[]"));
    answerWhenAsked(FakeHttpTransport::ok(bands(5)));
    QVERIFY(m_similar->isLooking());
    QTRY_COMPARE(m_similar->shelf().title, QStringLiteral("Because you like Mira Sol"));
    QVERIFY(!m_similar->isLooking());
}

void SimilarSongsTest::staysEmptyWithoutFavourites()
{
    m_similar->find({});
    QTest::qWait(20);
    QVERIFY(m_similar->shelf().items.isEmpty());
    QVERIFY(m_network->requests.isEmpty());
}

void SimilarSongsTest::asksAgainAfterAFailure()
{
    m_similar->find({kFan});
    QVERIFY(m_similar->isLooking());
    answerWhenAsked(FakeHttpTransport::failed(FailureKind::Network));
    QTRY_VERIFY(!m_similar->isLooking());
    QVERIFY(m_similar->shelf().items.isEmpty());

    m_similar->find({kFan});
    answerWhenAsked(FakeHttpTransport::ok(bands(6)));
    QTRY_COMPARE(m_similar->shelf().items.size(), 6);
}

void SimilarSongsTest::asksAgainOnceTheSongListIsAnother()
{
    m_similar->find({kFan});
    answerWhenAsked(FakeHttpTransport::ok(bands(6)));
    QTRY_COMPARE(m_similar->shelf().items.size(), 6);

    m_similar->lookAgain();
    QCOMPARE(m_similar->shelf().items.size(), 6);
    m_similar->find({kFan});
    answerWhenAsked(FakeHttpTransport::ok(bands(5)));
    QTRY_COMPARE(m_similar->shelf().items.size(), 5);
}

void SimilarSongsTest::clearingDropsALateAnswer()
{
    m_similar->find({kFan});
    QTRY_COMPARE(m_network->requestCount(kSimilar), 1);
    m_similar->clear();
    (void)m_network->answer(kSimilar, FakeHttpTransport::ok(bands(6)));
    QTest::qWait(20);
    QVERIFY(m_similar->shelf().items.isEmpty());
}

QTEST_GUILESS_MAIN(SimilarSongsTest)
#include "tst_similar_songs.moc"
