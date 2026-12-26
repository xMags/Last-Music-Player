#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <optional>

#include "FakeHttpTransport.h"
#include "SongListFixture.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaSearch.h"
#include "core/melometa/SongListStore.h"

using lmp::core::FailureKind;
using lmp::test::FakeHttpTransport;
namespace melometa = lmp::core::melometa;

namespace {

const QString kSongs = QStringLiteral("/recording-search/json");
const QString kArtists = QStringLiteral("/ws/2/artist");
const QString kAlbums = QStringLiteral("/ws/2/release-group");

} // namespace

// The song list first, then the online answers after it, one search at a time.
class MelometaSearchTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void listAnswersBeforeAnyoneIsAsked();
    void onlineResultsComeAfterTheListed();
    void aNewSearchStopsTheOldOne();
    void albumsCanBeAskedForAgain();
    void worksWithoutTheList();
    void aKnownArtistIsNotLookedUp();
    void aReplacedListIsReadAgain();

private:
    void writeList(const QList<lmp::test::FixtureSong>& songs) const;
    void search(const QString& query);

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<melometa::SongListStore> m_list;
    std::unique_ptr<melometa::MelometaClient> m_client;
    std::unique_ptr<melometa::MelometaSearch> m_search;
    std::optional<lmp::core::catalog::OnlineResults> m_results;
};

void MelometaSearchTest::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    writeList({{QStringLiteral("Get Lucky"), QStringLiteral("Daft Punk"), QStringLiteral("Random Access Memories"), 900},
               {QStringLiteral("One More Time"), QStringLiteral("Daft Punk"), QStringLiteral("Discovery"), 800}});
    m_network = std::make_unique<FakeHttpTransport>();
    m_list = std::make_unique<melometa::SongListStore>(m_folder->filePath(QStringLiteral("songs.bin")));
    m_client = std::make_unique<melometa::MelometaClient>(melometa::MelometaClient::Transports{
        .musicBrainz = *m_network, .listenBrainz = *m_network, .wikimedia = *m_network, .lrclib = *m_network});
    m_search = std::make_unique<melometa::MelometaSearch>(*m_list, *m_client, std::chrono::milliseconds(20));
    m_results.reset();
}

void MelometaSearchTest::cleanup()
{
    m_search.reset();
    m_client.reset();
    m_list.reset();
    m_network.reset();
    m_folder.reset();
}

void MelometaSearchTest::writeList(const QList<lmp::test::FixtureSong>& songs) const
{
    QFile file(m_folder->filePath(QStringLiteral("songs.bin")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::packedSongList(songs));
}

void MelometaSearchTest::search(const QString& query)
{
    m_search->start(query, [this](const lmp::core::catalog::OnlineResults& results) { m_results = results; });
}

void MelometaSearchTest::listAnswersBeforeAnyoneIsAsked()
{
    std::optional<qsizetype> askedBefore;
    m_search->start(QStringLiteral("get luck"), [this, &askedBefore](const lmp::core::catalog::OnlineResults& results) {
        askedBefore = askedBefore.value_or(m_network->requests.size());
        m_results = results;
    });
    QTRY_VERIFY(m_results.has_value());
    QCOMPARE(askedBefore, std::optional<qsizetype>(0));
    QCOMPARE(m_results->found.songs.constFirst().title, QStringLiteral("Get Lucky"));
    QCOMPARE(m_results->found.topKind, QStringLiteral("song"));
    QCOMPARE(m_results->songs, melometa::Progress::Waiting);
    QTRY_COMPARE(m_network->requests.size(), 3);
}

void MelometaSearchTest::onlineResultsComeAfterTheListed()
{
    search(QStringLiteral("get lucky"));
    QTRY_COMPARE(m_network->waitingCount(kSongs), 1);
    QVERIFY(m_network->answer(kSongs, FakeHttpTransport::ok(R"json([
        {"recording_name": "Get Lucky!", "recording_mbid": "a4a9b3e7-0000-4000-8000-000000000001",
         "artist_credit_name": "Daft Punk"},
        {"recording_name": "Get Lucky", "recording_mbid": "a4a9b3e7-0000-4000-8000-000000000002",
         "artist_credit_name": "Someone Else"}])json")));
    QTRY_COMPARE(m_results->songs, melometa::Progress::Done);
    // The same song under another id is not shown twice.
    QCOMPARE(m_results->found.songs.size(), 2);
    QCOMPARE(m_results->found.songs.at(0).artist, QStringLiteral("Daft Punk"));
    QCOMPARE(m_results->found.songs.at(1).artist, QStringLiteral("Someone Else"));
}

void MelometaSearchTest::aNewSearchStopsTheOldOne()
{
    search(QStringLiteral("get lucky"));
    QTRY_COMPARE(m_network->waitingCount(kSongs), 1);
    int oldCalls = 0;
    m_search->start(QStringLiteral("one more"), [&oldCalls](const auto&) { ++oldCalls; });
    // The list may have answered already; nothing may follow.
    oldCalls = 0;
    search(QStringLiteral("one more time"));
    QTRY_COMPARE(m_results->found.songs.constFirst().title, QStringLiteral("One More Time"));
    // The first search's answer comes too late.
    QVERIFY(m_network->answer(kSongs, FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_COMPARE(m_network->requestCount(kSongs), 2);
    QCOMPARE(m_results->songs, melometa::Progress::Waiting);
    QCOMPARE(oldCalls, 0);
}

void MelometaSearchTest::albumsCanBeAskedForAgain()
{
    search(QStringLiteral("homework"));
    QTRY_COMPARE(m_network->waitingCount(kAlbums), 1);
    QVERIFY(m_network->answer(kAlbums, FakeHttpTransport::failed(FailureKind::RateLimited, 503)));
    QTRY_COMPARE(m_results->albums, melometa::Progress::Failed);

    m_search->retryAlbums();
    QCOMPARE(m_results->albums, melometa::Progress::Waiting);
    QVERIFY(m_network->answer(kAlbums, FakeHttpTransport::ok(R"json({"release-groups": [
        {"id": "00000000-0000-4000-8000-000000000001", "title": "Homework", "primary-type": "Album",
         "score": 100, "artist-credit": [{"name": "Daft Punk"}]}]})json")));
    QTRY_COMPARE(m_results->albums, melometa::Progress::Done);
    QCOMPARE(m_results->found.albums.constLast().title, QStringLiteral("Homework"));
}

void MelometaSearchTest::worksWithoutTheList()
{
    QVERIFY(QFile::remove(m_folder->filePath(QStringLiteral("songs.bin"))));
    search(QStringLiteral("daft punk"));
    QTRY_COMPARE(m_network->waitingCount(kArtists), 1);
    QVERIFY(m_results->found.songs.isEmpty());
    QVERIFY(m_network->answer(kArtists, FakeHttpTransport::ok(R"json({"artists": [
        {"id": "056e4f3e-d505-4dad-8ec1-d04f521cbb56", "name": "Daft Punk", "score": 100}]})json")));
    QTRY_COMPARE(m_results->found.topKind, QStringLiteral("artist"));
}

void MelometaSearchTest::aKnownArtistIsNotLookedUp()
{
    search(QStringLiteral("Daft Punk"));
    QTRY_COMPARE(m_network->requestCount(kAlbums), 1);
    QCOMPARE(m_results->found.topKind, QStringLiteral("artist"));
    QCOMPARE(m_network->requestCount(kArtists), 0);
}

void MelometaSearchTest::aReplacedListIsReadAgain()
{
    QTRY_VERIFY(m_list->find(QStringLiteral("get lucky")).result().songs.size() == 1);
    writeList({{QStringLiteral("New Song"), QStringLiteral("New Artist"), QString(), 5}});
    QFile file(m_folder->filePath(QStringLiteral("songs.bin")));
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(60), QFileDevice::FileModificationTime));
    file.close();
    QCOMPARE(m_list->find(QStringLiteral("new song")).result().songs.size(), 1);
}

QTEST_GUILESS_MAIN(MelometaSearchTest)
#include "tst_melometa_search.moc"
