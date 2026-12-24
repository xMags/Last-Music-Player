#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QObject>
#include <QTemporaryDir>
#include <QTest>

#include <memory>
#include <optional>

#include "FakeHttpTransport.h"
#include "SongListFixture.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaIds.h"
#include "core/melometa/MelometaPages.h"
#include "core/melometa/MelometaSource.h"
#include "core/melometa/SongListStore.h"
#include "core/melometa/StoredAnswers.h"

using lmp::core::FailureKind;
using lmp::core::account::LibraryArtistIdentity;
using lmp::core::melometa::ArtistPage;
using lmp::core::melometa::Progress;
using lmp::core::melometa::StoredAnswers;
using lmp::test::FakeHttpTransport;
namespace catalog = lmp::core::catalog;
namespace melometa = lmp::core::melometa;

namespace {

const QString kReleases = QStringLiteral("/ws/2/release-group");
const QString kSimilar = QStringLiteral("/similar-artists/json");
const QString kWikidata = QStringLiteral("/w/api.php");

[[nodiscard]] LibraryArtistIdentity artist(const QString& name)
{
    const QString id = lmp::test::fixtureId(name);
    return {id, melometa::artistUrl(id), name, QString(melometa::MelometaTag)};
}

[[nodiscard]] QString artistPath(const QString& name)
{
    return QStringLiteral("/ws/2/artist/") + lmp::test::fixtureId(name);
}

[[nodiscard]] lmp::core::net::HttpRequest requestTo(const QString& path)
{
    lmp::core::net::HttpRequest request;
    request.url = QUrl(QStringLiteral("https://service.example.test") + path);
    return request;
}

} // namespace

// Artist pages that fill in part by part, album pages, and the answers kept
// on disk between visits.
class MelometaPagesTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void artistShowsTopSongsBeforeAnyAnswer();
    void artistFillsInPartByPart();
    void artistFailsOnlyWithNothingToShow();
    void anotherArtistEndsTheFirst();
    void sectionsOpenInFull();
    void albumsOpenByReleaseOrGroup();
    void freshAnswerIsNotAskedForAgain();
    void oldAnswerServesWhenTheServiceDoesNot();
    void cancellingStopsTheRequest();
    void oldestAnswersGoFirst();
    void languagesEndInEnglish();

private:
    void open(const QString& name);
    [[nodiscard]] QStringList sections() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<melometa::SongListStore> m_list;
    std::unique_ptr<melometa::MelometaClient> m_client;
    std::unique_ptr<melometa::MelometaPages> m_pages;
    std::optional<lmp::core::Result<ArtistPage>> m_page;
};

namespace {

const QByteArray kTwoReleases = R"json({"release-groups": [
    {"id": "00000000-0000-4000-8000-000000000001", "title": "Discovery", "primary-type": "Album"},
    {"id": "00000000-0000-4000-8000-000000000002", "title": "Get Lucky", "primary-type": "Single"}]})json";
const QByteArray kFacts = R"json({"id": "%1", "name": "Daft Punk", "genres": [{"name": "house", "count": 1}],
        "relations": [{"url": {"resource": "https://www.wikidata.org/wiki/Q185828"}}]})json";
const QByteArray kSources = R"json({"entities": {"Q185828": {
    "claims": {"P18": [{"mainsnak": {"datavalue": {"value": "Duo.jpg"}}}]},
    "sitelinks": {"enwiki": {"title": "Daft Punk"}}}}})json";
const QByteArray kPhoto = R"json({"query": {"pages": {"1": {"imageinfo": [{
    "thumburl": "https://thumb.wikimedia.org/duo.jpg",
    "extmetadata": {"LicenseShortName": {"value": "CC0"}}}]}}}})json";

} // namespace

void MelometaPagesTest::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    QFile file(m_folder->filePath(QStringLiteral("songs.bin")));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(lmp::test::packedSongList(
        {{QStringLiteral("Get Lucky"), QStringLiteral("Daft Punk"), QStringLiteral("Random Access Memories"), 900}}));
    file.close();
    m_network = std::make_unique<FakeHttpTransport>();
    m_list = std::make_unique<melometa::SongListStore>(file.fileName());
    m_client = std::make_unique<melometa::MelometaClient>(melometa::MelometaClient::Transports{
        .musicBrainz = *m_network, .listenBrainz = *m_network, .wikimedia = *m_network, .lrclib = *m_network});
    m_pages = std::make_unique<melometa::MelometaPages>(*m_list, *m_client, QStringList{QStringLiteral("en")});
    m_page.reset();
}

void MelometaPagesTest::cleanup()
{
    m_pages.reset();
    m_client.reset();
    m_list.reset();
    m_network.reset();
    m_folder.reset();
}

void MelometaPagesTest::open(const QString& name)
{
    m_pages->openArtist(artist(name), [this](const lmp::core::Result<ArtistPage>& page) { m_page = page; });
}

QStringList MelometaPagesTest::sections() const
{
    QStringList ids;
    for (const catalog::Shelf& shelf : m_page->value().detail.sections) {
        ids.append(shelf.id);
    }
    return ids;
}

void MelometaPagesTest::artistShowsTopSongsBeforeAnyAnswer()
{
    open(QStringLiteral("Daft Punk"));
    QTRY_VERIFY(m_page.has_value());
    QVERIFY(*m_page);
    QCOMPARE(m_page->value().detail.item.title, QStringLiteral("Daft Punk"));
    QCOMPARE(sections(), QStringList{QStringLiteral("top-songs")});
    QCOMPARE(m_page->value().releases, Progress::Waiting);
}

void MelometaPagesTest::artistFillsInPartByPart()
{
    open(QStringLiteral("Daft Punk"));
    QTRY_VERIFY(m_page.has_value());
    QVERIFY(m_network->answer(kReleases, FakeHttpTransport::ok(kTwoReleases)));
    QTRY_COMPARE(sections(), QStringList({QStringLiteral("top-songs"), QStringLiteral("albums"), QStringLiteral("singles")}));
    QVERIFY(m_network->answer(kSimilar, FakeHttpTransport::failed(FailureKind::Network)));

    QVERIFY(m_network->answer(artistPath(QStringLiteral("Daft Punk")),
                              FakeHttpTransport::ok(QByteArray(kFacts).replace(
                                  "%1", lmp::test::fixtureId(QStringLiteral("Daft Punk")).toLatin1()))));
    QTRY_COMPARE(m_network->waitingCount(kWikidata), 1);
    QVERIFY(m_network->answer(kWikidata, FakeHttpTransport::ok(kSources)));
    // The picture's request has the same path as Wikidata's.
    QTRY_COMPARE(m_network->waitingCount(kWikidata), 1);
    QVERIFY(m_network->answer(kWikidata, FakeHttpTransport::ok(kPhoto)));
    QTRY_COMPARE(m_page->value().photoCredit, QStringLiteral("CC0, Wikimedia Commons"));
    QCOMPARE(m_page->value().detail.item.artworkUrl, QStringLiteral("https://thumb.wikimedia.org/duo.jpg"));
    QCOMPARE(m_page->value().detail.item.genreNames, QStringList{QStringLiteral("House")});
}

void MelometaPagesTest::artistFailsOnlyWithNothingToShow()
{
    open(QStringLiteral("Unknown Band"));
    QTRY_COMPARE(m_network->requests.size(), 3);
    QVERIFY(m_network->answer(kReleases, FakeHttpTransport::failed(FailureKind::Network)));
    QCoreApplication::processEvents();
    QVERIFY(!m_page.has_value());
    QVERIFY(m_network->answer(artistPath(QStringLiteral("Unknown Band")), FakeHttpTransport::failed(FailureKind::Network)));
    QTRY_VERIFY(m_page.has_value());
    QVERIFY(!*m_page);
}

void MelometaPagesTest::anotherArtistEndsTheFirst()
{
    int calls = 0;
    m_pages->openArtist(artist(QStringLiteral("Daft Punk")), [&calls](const auto&) { ++calls; });
    m_pages->openArtist({QStringLiteral("not-an-id"), {}, QStringLiteral("X"), QString(melometa::MelometaTag)},
                        [this](const lmp::core::Result<ArtistPage>& page) { m_page = page; });
    QVERIFY(m_page.has_value());
    QCOMPARE(m_page->failure().kind, FailureKind::NotFound);
    QVERIFY(m_network->answer(kReleases, FakeHttpTransport::ok(kTwoReleases)));
    (void)m_list->songsBy(QString(), 1).result();
    QCoreApplication::processEvents();
    QCOMPARE(calls, 0);
}

void MelometaPagesTest::sectionsOpenInFull()
{
    m_network->script(kReleases, FakeHttpTransport::ok(kTwoReleases));
    const auto singles = m_pages->artistSection(artist(QStringLiteral("Daft Punk")), catalog::ArtistSection::Singles,
                                                QStringLiteral("Singles"));
    QTRY_VERIFY(singles.isFinished());
    QCOMPARE(singles.result().value().items.size(), 1);
    QCOMPARE(singles.result().value().items.constFirst().title, QStringLiteral("Get Lucky"));
}

void MelometaPagesTest::albumsOpenByReleaseOrGroup()
{
    const QString id = lmp::test::fixtureId(QStringLiteral("album"));
    (void)m_pages->album({id, melometa::releaseGroupUrl(id), QStringLiteral("A"), QString(melometa::MelometaTag)});
    QCOMPARE(m_network->requests.constLast().url.path(), QStringLiteral("/ws/2/release"));
    // A song names its album by a release, without an address.
    (void)m_pages->album({id, {}, QStringLiteral("A"), QString(melometa::MelometaTag)});
    QCOMPARE(m_network->requests.constLast().url.path(), QStringLiteral("/ws/2/release/") + id);
    QVERIFY(!m_pages->album({id, {}, QStringLiteral("A"), QStringLiteral("other")}).result());
}

void MelometaPagesTest::freshAnswerIsNotAskedForAgain()
{
    StoredAnswers stored(*m_network, m_folder->filePath(QStringLiteral("answers")));
    m_network->script(QStringLiteral("/a"), FakeHttpTransport::ok("one"));
    const auto first = stored.send(requestTo(QStringLiteral("/a")));
    QTRY_VERIFY(first.isFinished());
    const auto second = stored.send(requestTo(QStringLiteral("/a")));
    QTRY_VERIFY(second.isFinished());
    QCOMPARE(second.result().value().body, QByteArray("one"));
    QCOMPARE(m_network->requestCount(QStringLiteral("/a")), 1);
}

void MelometaPagesTest::oldAnswerServesWhenTheServiceDoesNot()
{
    const QDir folder(m_folder->filePath(QStringLiteral("answers")));
    {
        StoredAnswers stored(*m_network, folder.path());
        m_network->script(QStringLiteral("/a"), FakeHttpTransport::ok("old"));
        const auto first = stored.send(requestTo(QStringLiteral("/a")));
        QTRY_VERIFY(first.isFinished());
    }
    QFile file(folder.filePath(folder.entryList(QDir::Files).constFirst()));
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(QDateTime::currentDateTimeUtc().addDays(-8), QFileDevice::FileModificationTime));
    file.close();

    StoredAnswers stored(*m_network, folder.path());
    m_network->script(QStringLiteral("/a"), FakeHttpTransport::failed(FailureKind::RateLimited, 503));
    const auto busy = stored.send(requestTo(QStringLiteral("/a")));
    QTRY_VERIFY(busy.isFinished());
    QCOMPARE(busy.result().value().body, QByteArray("old"));

    m_network->script(QStringLiteral("/a"), FakeHttpTransport::ok("new"));
    const auto renewed = stored.send(requestTo(QStringLiteral("/a")));
    QTRY_VERIFY(renewed.isFinished());
    QCOMPARE(renewed.result().value().body, QByteArray("new"));
}

void MelometaPagesTest::cancellingStopsTheRequest()
{
    StoredAnswers stored(*m_network, m_folder->filePath(QStringLiteral("answers")));
    auto answer = stored.send(requestTo(QStringLiteral("/a")));
    QTRY_COMPARE(m_network->waitingCount(QStringLiteral("/a")), 1);
    answer.cancel();
    QTRY_VERIFY(answer.isFinished());
    // Late: nobody is waiting, and it is not kept.
    QVERIFY(m_network->answer(QStringLiteral("/a"), FakeHttpTransport::ok("late")));
    const auto unanswered = stored.send(requestTo(QStringLiteral("/b")));
    QTRY_COMPARE(m_network->waitingCount(QStringLiteral("/b")), 1);
    QVERIFY(!unanswered.isFinished());
}

void MelometaPagesTest::oldestAnswersGoFirst()
{
    const QDir folder(m_folder->filePath(QStringLiteral("answers")));
    QVERIFY(QDir().mkpath(folder.path()));
    QFile old(folder.filePath(QStringLiteral("old")));
    QVERIFY(old.open(QIODevice::WriteOnly));
    old.write(QByteArray(80, 'x'));
    old.flush();
    QVERIFY(old.setFileTime(QDateTime::currentDateTimeUtc().addDays(-1), QFileDevice::FileModificationTime));
    old.close();

    StoredAnswers stored(*m_network, folder.path(), 100);
    m_network->script(QStringLiteral("/a"), FakeHttpTransport::ok(QByteArray(60, 'y')));
    const auto answer = stored.send(requestTo(QStringLiteral("/a")));
    QTRY_VERIFY(answer.isFinished());
    QTRY_VERIFY(!old.exists());
    QCOMPARE(folder.entryList(QDir::Files).size(), 1);
}

void MelometaPagesTest::languagesEndInEnglish()
{
    QCOMPARE(melometa::wikipediaLanguages(QStringLiteral("pt_BR")), QStringList({QStringLiteral("pt"), QStringLiteral("en")}));
    QCOMPARE(melometa::wikipediaLanguages(QStringLiteral("en_GB")), QStringList{QStringLiteral("en")});
    QCOMPARE(melometa::wikipediaLanguages(QStringLiteral("C")), QStringList{QStringLiteral("en")});
}

QTEST_GUILESS_MAIN(MelometaPagesTest)
#include "tst_melometa_pages.moc"
