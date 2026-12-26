#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>

#include "DailyListsFixture.h"
#include "FakeHttpTransport.h"
#include "FakePlaybackClock.h"
#include "SongListFixture.h"
#include "core/library/UserDataOperationGate.h"
#include "core/melometa/ListsDownload.h"

using lmp::core::FailureKind;
using lmp::core::UserDataOperationGate;
using lmp::core::melometa::ListsDownload;
using lmp::test::FakeHttpTransport;

namespace {

const QString kIndex = QStringLiteral("/lists/index.json");
const QString kIndia = QStringLiteral("in");
const QString kBrazil = QStringLiteral("br");

[[nodiscard]] QByteArray songListOf(const QString& title)
{
    return lmp::test::packedSongList({{.title = title, .artist = QStringLiteral("Mira Sol"), .listeners = 10}});
}

[[nodiscard]] QByteArray contentOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

[[nodiscard]] bool writeFile(const QString& path, const QByteArray& content)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(content) == content.size();
}

[[nodiscard]] std::uint64_t milliseconds(std::chrono::milliseconds time)
{
    return static_cast<std::uint64_t>(time.count());
}

} // namespace

// Which of Melometa's lists are downloaded, when, and what is let onto this
// PC.
class ListsDownloadTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void anEmptyPcGetsEveryList();
    void whatIsHereIsNotDownloadedAgain();
    void aFileChangedByHandIsReplaced();
    void onlyWhatIsNewIsDownloadedLater();
    void withoutAnAddressNobodyIsAsked();
    void nothingIsAskedWhileItIsNotInUse();
    void anotherSourceStopsItAtOnce();
    void offlineItWaitsForTheConnection();
    void theSongListWaitsOutAMeteredConnection();
    void aConnectionThatBecomesMeteredStopsTheSongList();
    void failuresMakeItWaitLonger();
    void aRefusedFileKeepsTheOldOne_data();
    void aRefusedFileKeepsTheOldOne();
    void aFileBeingReadIsReplacedLater();
    void aCountryIsBroughtWhenItIsOpened();
    void aCountryThatCannotBeHadKeepsNobodyWaiting();
    void homesNewCountryIsBrought();
    void deletingAllDataTakesTheLists();
    void nothingIsWrittenWhileDataIsDeleted();
    void leftoversAreClearedAway();

private:
    void makeDownload(const QUrl& address = QUrl(QStringLiteral("https://lists.example/lists/")));
    // Publishes a file: names it in the index. Its address on the host.
    QString publish(const QString& name, const QByteArray& content);
    void publishEverything();
    void answerIndex();
    // Answers the lists of Home as soon as they are asked for.
    void scriptHomeLists();
    [[nodiscard]] QByteArray index() const;
    [[nodiscard]] QString local(const QString& name) const { return m_folder->filePath(name); }
    // Every file on this PC is the published one.
    [[nodiscard]] bool isComplete() const;

    std::unique_ptr<QTemporaryDir> m_folder;
    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<FakePlaybackClock> m_clock;
    std::unique_ptr<UserDataOperationGate> m_gate;
    std::unique_ptr<ListsDownload> m_download;
    // What the host has.
    QJsonObject m_index;
    QByteArray m_daily;
    QByteArray m_india;
    QByteArray m_songs;
    QString m_dailyPath;
    QString m_indiaPath;
    QString m_brazilPath;
    QString m_songsPath;

    bool m_allowed = true;
    bool m_online = true;
    bool m_metered = false;
    QString m_country;
};

void ListsDownloadTest::init()
{
    m_folder = std::make_unique<QTemporaryDir>();
    m_network = std::make_unique<FakeHttpTransport>();
    m_clock = std::make_unique<FakePlaybackClock>();
    m_gate = std::make_unique<UserDataOperationGate>();
    m_allowed = true;
    m_online = true;
    m_metered = false;
    m_country = kIndia;
    publishEverything();
    makeDownload();
}

void ListsDownloadTest::cleanup()
{
    m_download.reset();
}

void ListsDownloadTest::makeDownload(const QUrl& address)
{
    m_download.reset();
    m_download = std::make_unique<ListsDownload>(ListsDownload::Dependencies{
        .transport = *m_network,
        .clock = *m_clock,
        .gate = *m_gate,
        .userAgent = "TestApp/1.0",
        .address = address,
        .paths = {.songList = local(QStringLiteral("songs.bin")),
                  .dailyLists = local(QStringLiteral("daily.json")),
                  .record = local(QStringLiteral("lists.json"))},
        .allowed = [this]() { return m_allowed; },
        .online = [this]() { return m_online; },
        .metered = [this]() { return m_metered; },
        .homeCountry = [this]() { return m_country; }});
}

QString ListsDownloadTest::publish(const QString& name, const QByteArray& content)
{
    const QString sha256 = QString::fromLatin1(QCryptographicHash::hash(content, QCryptographicHash::Sha256).toHex());
    const bool isCountry = name.size() == 2;
    const QString path = QStringLiteral("%1%2-%3.%4")
                             .arg(isCountry ? QStringLiteral("countries/") : QString(), name, sha256.left(12),
                                  name == QLatin1StringView("songs") ? QStringLiteral("bin") : QStringLiteral("json"));
    const QJsonObject file{{QStringLiteral("path"), path},
                           {QStringLiteral("sha256"), sha256},
                           {QStringLiteral("bytes"), content.size()}};
    if (isCountry) {
        QJsonObject countries = m_index.value(QLatin1StringView("countries")).toObject();
        countries.insert(name, file);
        m_index.insert(QStringLiteral("countries"), countries);
    } else {
        m_index.insert(name, file);
    }
    return QStringLiteral("/lists/") + path;
}

void ListsDownloadTest::publishEverything()
{
    m_index = {{QStringLiteral("format"), 1}};
    m_daily = lmp::test::dailyListsJson();
    m_india = lmp::test::countryListsJson();
    m_songs = songListOf(QStringLiteral("Lanterns"));
    m_dailyPath = publish(QStringLiteral("daily"), m_daily);
    m_songsPath = publish(QStringLiteral("songs"), m_songs);
    m_indiaPath = publish(kIndia, m_india);
    m_brazilPath = publish(kBrazil, m_india + '\n');
}

void ListsDownloadTest::scriptHomeLists()
{
    m_network->script(m_dailyPath, FakeHttpTransport::ok(m_daily));
    m_network->script(m_indiaPath, FakeHttpTransport::ok(m_india));
}

QByteArray ListsDownloadTest::index() const
{
    return QJsonDocument(m_index).toJson();
}

void ListsDownloadTest::answerIndex()
{
    QTRY_COMPARE(m_network->waitingCount(kIndex), 1);
    QVERIFY(m_network->answer(kIndex, FakeHttpTransport::ok(index())));
}

bool ListsDownloadTest::isComplete() const
{
    return contentOf(local(QStringLiteral("daily.json"))) == m_daily
        && contentOf(local(QStringLiteral("daily-in.json"))) == m_india
        && contentOf(local(QStringLiteral("songs.bin"))) == m_songs;
}

void ListsDownloadTest::anEmptyPcGetsEveryList()
{
    QSignalSpy homeLists(m_download.get(), &ListsDownload::homeListsChanged);
    QSignalSpy songList(m_download.get(), &ListsDownload::songListChanged);
    QSignalSpy bringing(m_download.get(), &ListsDownload::bringingHomeListsChanged);
    QVERIFY(!m_download->isBringingHomeLists());
    m_download->update();
    QVERIFY(m_download->isBringingHomeLists());
    answerIndex();
    // Only the country Home shows, and the song list after these.
    QCOMPARE(m_network->requests.size(), 3);
    QCOMPARE(m_network->requestCount(m_brazilPath), 0);
    for (const lmp::core::net::HttpRequest& request : m_network->requests) {
        QCOMPARE(request.url.host(), QStringLiteral("lists.example"));
        QCOMPARE(request.headers.size(), 1);
        QCOMPARE(request.header("User-Agent"), QByteArray("TestApp/1.0"));
        QVERIFY(request.redirects == lmp::core::net::RedirectPolicy::Refuse);
    }
    QCOMPARE(m_network->requests.at(1).maxResponseBytes, m_daily.size());

    QVERIFY(m_network->answer(m_dailyPath, FakeHttpTransport::ok(m_daily)));
    QTRY_COMPARE(contentOf(local(QStringLiteral("daily.json"))), m_daily);
    QTest::qWait(50);
    // Home changes once, when its country has come as well.
    QCOMPARE(homeLists.count(), 0);
    QVERIFY(m_network->answer(m_indiaPath, FakeHttpTransport::ok(m_india)));
    QTRY_COMPARE(homeLists.count(), 1);
    // The song list does not count.
    QVERIFY(!m_download->isBringingHomeLists());
    QCOMPARE(bringing.count(), 2);

    QCOMPARE(m_network->requestCount(m_songsPath), 1);
    QVERIFY(m_network->answer(m_songsPath, FakeHttpTransport::ok(m_songs)));
    QTRY_COMPARE(songList.count(), 1);
    QVERIFY(isComplete());
    QCOMPARE(homeLists.count(), 1);
}

void ListsDownloadTest::whatIsHereIsNotDownloadedAgain()
{
    // Put there by hand: found out by its content.
    QVERIFY(writeFile(local(QStringLiteral("songs.bin")), m_songs));
    QVERIFY(writeFile(local(QStringLiteral("daily.json")), m_daily));
    QVERIFY(writeFile(local(QStringLiteral("daily-in.json")), m_india));
    for (int start = 1; start <= 2; ++start) {
        makeDownload();
        m_download->update();
        answerIndex();
        QCOMPARE(m_network->requests.size(), start);
    }

    // Known by its size and date from then on, without being read.
    const QString songs = local(QStringLiteral("songs.bin"));
    const QDateTime modified = QFileInfo(songs).lastModified();
    QFile file(songs);
    QVERIFY(file.open(QIODevice::ReadWrite));
    QCOMPARE(file.write("x"), 1);
    QVERIFY(file.flush());
    QVERIFY(file.setFileTime(modified, QFileDevice::FileModificationTime));
    file.close();
    makeDownload();
    m_download->update();
    answerIndex();
    QCOMPARE(m_network->requests.size(), 3);
}

void ListsDownloadTest::aFileChangedByHandIsReplaced()
{
    QVERIFY(writeFile(local(QStringLiteral("songs.bin")), songListOf(QStringLiteral("Older"))));
    scriptHomeLists();
    m_network->script(m_songsPath, FakeHttpTransport::ok(m_songs));
    m_download->update();
    answerIndex();
    QTRY_VERIFY(isComplete());
}

void ListsDownloadTest::onlyWhatIsNewIsDownloadedLater()
{
    aFileChangedByHandIsReplaced();
    m_network->requests.clear();
    // Nothing is asked before its time, whatever else changes.
    m_download->update();
    m_clock->advance(milliseconds(ListsDownload::RenewAfter) - 1);
    m_download->update();
    QTest::qWait(50);
    QVERIFY(m_network->requests.isEmpty());

    m_songs = songListOf(QStringLiteral("Newer"));
    m_songsPath = publish(QStringLiteral("songs"), m_songs);
    m_network->script(m_songsPath, FakeHttpTransport::ok(m_songs));
    m_clock->advance(1);
    answerIndex();
    QTRY_VERIFY(isComplete());
    QCOMPARE(m_network->requests.size(), 2);
}

void ListsDownloadTest::withoutAnAddressNobodyIsAsked()
{
    makeDownload(QUrl());
    m_download->update();
    QVERIFY(m_download->fetchCountry(kIndia).isFinished());
    QTest::qWait(50);
    QVERIFY(m_network->requests.isEmpty());
}

void ListsDownloadTest::nothingIsAskedWhileItIsNotInUse()
{
    m_allowed = false;
    m_download->update();
    QVERIFY(m_download->fetchCountry(kIndia).isFinished());
    m_clock->advance(milliseconds(ListsDownload::RenewAfter) * 2);
    QTest::qWait(50);
    QVERIFY(m_network->requests.isEmpty());
}

void ListsDownloadTest::anotherSourceStopsItAtOnce()
{
    m_download->update();
    answerIndex();
    const QFuture<void> brazil = m_download->fetchCountry(kBrazil);
    QVERIFY(!brazil.isFinished());
    m_allowed = false;
    m_download->update();
    QVERIFY(brazil.isFinished());

    // An answer that comes all the same is dropped.
    QVERIFY(m_network->answer(m_dailyPath, FakeHttpTransport::ok(m_daily)));
    m_clock->advance(milliseconds(ListsDownload::RenewAfter) * 2);
    QTest::qWait(50);
    QVERIFY(!QFile::exists(local(QStringLiteral("daily.json"))));
    QCOMPARE(m_network->requestCount(kIndex), 1);

    // Back in use, it asks at once.
    m_allowed = true;
    m_download->update();
    QTRY_COMPARE(m_network->requestCount(kIndex), 2);
}

void ListsDownloadTest::offlineItWaitsForTheConnection()
{
    m_online = false;
    m_download->update();
    QTest::qWait(50);
    QVERIFY(m_network->requests.isEmpty());
    m_online = true;
    m_download->update();
    QTRY_COMPARE(m_network->requestCount(kIndex), 1);
}

void ListsDownloadTest::theSongListWaitsOutAMeteredConnection()
{
    scriptHomeLists();
    QSignalSpy homeLists(m_download.get(), &ListsDownload::homeListsChanged);
    m_metered = true;
    m_download->update();
    answerIndex();
    QTRY_COMPARE(homeLists.count(), 1);
    QCOMPARE(m_network->requestCount(m_songsPath), 0);

    m_metered = false;
    m_download->update();
    QCOMPARE(m_network->requestCount(m_songsPath), 1);
    QCOMPARE(m_network->requestCount(kIndex), 1);
}

void ListsDownloadTest::aConnectionThatBecomesMeteredStopsTheSongList()
{
    scriptHomeLists();
    m_download->update();
    answerIndex();
    QTRY_COMPARE(m_network->requestCount(m_songsPath), 1);
    m_metered = true;
    m_download->update();
    QVERIFY(m_network->answer(m_songsPath, FakeHttpTransport::ok(m_songs)));
    QTest::qWait(50);
    QVERIFY(!QFile::exists(local(QStringLiteral("songs.bin"))));

    m_metered = false;
    m_download->update();
    QCOMPARE(m_network->requestCount(m_songsPath), 2);
}

void ListsDownloadTest::failuresMakeItWaitLonger()
{
    std::uint64_t wait = milliseconds(ListsDownload::FirstRetryAfter);
    m_download->update();
    for (int asked = 1; asked <= 8; ++asked) {
        QTRY_COMPARE(m_network->waitingCount(kIndex), 1);
        QCOMPARE(m_network->requestCount(kIndex), asked);
        QVERIFY(m_network->answer(kIndex, FakeHttpTransport::failed(FailureKind::Network)));
        QTRY_VERIFY(!m_download->isBringingHomeLists());
        // Other changes don't make it ask sooner.
        m_download->update();
        m_clock->advance(wait - 1);
        QTest::qWait(10);
        QCOMPARE(m_network->requestCount(kIndex), asked);
        m_clock->advance(1);
        wait = std::min(wait * ListsDownload::RetryGrowth, milliseconds(ListsDownload::LongestRetryAfter));
    }

    // A success starts over.
    scriptHomeLists();
    m_network->script(m_songsPath, FakeHttpTransport::ok(m_songs));
    answerIndex();
    QTRY_VERIFY(isComplete());
    QTest::qWait(50);
    m_clock->advance(milliseconds(ListsDownload::RenewAfter));
    QTRY_COMPARE(m_network->waitingCount(kIndex), 1);
    QVERIFY(m_network->answer(kIndex, FakeHttpTransport::ok("<html>")));
    m_clock->advance(milliseconds(ListsDownload::FirstRetryAfter));
    QTRY_COMPARE(m_network->waitingCount(kIndex), 1);
}

void ListsDownloadTest::aRefusedFileKeepsTheOldOne_data()
{
    QTest::addColumn<QByteArray>("published");
    QTest::addColumn<QByteArray>("answer");
    const QByteArray newer = songListOf(QStringLiteral("Newer"));
    QByteArray changed = newer;
    changed[changed.size() - 1] = static_cast<char>(~changed.back());
    QTest::newRow("another checksum") << newer << changed;
    QTest::newRow("cut short") << newer << newer.chopped(1);
    QTest::newRow("longer than announced") << newer << newer + 'x';
    QTest::newRow("no song list") << QByteArray("something else") << QByteArray("something else");
}

void ListsDownloadTest::aRefusedFileKeepsTheOldOne()
{
    QFETCH(QByteArray, published);
    QFETCH(QByteArray, answer);
    const QByteArray older = songListOf(QStringLiteral("Older"));
    QVERIFY(writeFile(local(QStringLiteral("songs.bin")), older));
    m_songsPath = publish(QStringLiteral("songs"), published);
    m_network->script(m_songsPath, FakeHttpTransport::ok(answer));
    scriptHomeLists();
    QSignalSpy songList(m_download.get(), &ListsDownload::songListChanged);
    QSignalSpy homeLists(m_download.get(), &ListsDownload::homeListsChanged);
    m_download->update();
    answerIndex();

    // The other lists come all the same.
    QTRY_COMPARE(homeLists.count(), 1);
    QTRY_COMPARE(m_network->requestCount(m_songsPath), 1);
    QTest::qWait(50);
    QCOMPARE(contentOf(local(QStringLiteral("songs.bin"))), older);
    QCOMPARE(songList.count(), 0);
    m_download->update();
    QCOMPARE(m_network->requestCount(m_songsPath), 1);

    // Asked for again after a wait, by a new index.
    m_clock->advance(milliseconds(ListsDownload::FirstRetryAfter));
    answerIndex();
    QCOMPARE(m_network->requestCount(m_songsPath), 2);
    QCOMPARE(m_network->requestCount(m_dailyPath), 1);
}

void ListsDownloadTest::aFileBeingReadIsReplacedLater()
{
    const QString path = local(QStringLiteral("daily.json"));
    QVERIFY(writeFile(path, m_india));
    QFile reader(path);
    QVERIFY(reader.open(QIODevice::ReadOnly));
    m_country.clear();
    m_metered = true;
    m_network->script(m_dailyPath, FakeHttpTransport::ok(m_daily));
    QSignalSpy homeLists(m_download.get(), &ListsDownload::homeListsChanged);
    m_download->update();
    answerIndex();
    QTest::qWait(300);
    QCOMPARE(homeLists.count(), 0);
    QCOMPARE(contentOf(path), m_india);

    reader.close();
    QTRY_COMPARE(homeLists.count(), 1);
    QCOMPARE(contentOf(path), m_daily);
}

void ListsDownloadTest::aCountryIsBroughtWhenItIsOpened()
{
    m_metered = true;
    scriptHomeLists();
    QSignalSpy homeLists(m_download.get(), &ListsDownload::homeListsChanged);
    QSignalSpy countryLists(m_download.get(), &ListsDownload::countryListsChanged);
    // Opened before the index is here.
    const QFuture<void> brazil = m_download->fetchCountry(kBrazil);
    answerIndex();
    QVERIFY(!brazil.isFinished());
    QCOMPARE(m_network->requestCount(m_brazilPath), 1);
    QTRY_COMPARE(homeLists.count(), 1);

    QVERIFY(m_network->answer(m_brazilPath, FakeHttpTransport::ok(m_india + '\n')));
    QTRY_VERIFY(brazil.isFinished());
    QVERIFY(QFile::exists(local(QStringLiteral("daily-br.json"))));
    QCOMPARE(countryLists.count(), 1);
    QCOMPARE(homeLists.count(), 1);

    // Here now: nothing to wait for.
    QVERIFY(m_download->fetchCountry(kBrazil).isFinished());
    QCOMPARE(m_network->requestCount(m_brazilPath), 1);
}

void ListsDownloadTest::aCountryThatCannotBeHadKeepsNobodyWaiting()
{
    QVERIFY(m_download->fetchCountry(QStringLiteral("../x")).isFinished());
    QVERIFY(m_download->fetchCountry(QString()).isFinished());
    QVERIFY(m_network->requests.isEmpty());

    m_download->update();
    answerIndex();
    QVERIFY(m_download->fetchCountry(QStringLiteral("zz")).isFinished());

    const QFuture<void> brazil = m_download->fetchCountry(kBrazil);
    QVERIFY(m_network->answer(m_brazilPath, FakeHttpTransport::failed(FailureKind::NotFound, 404)));
    QVERIFY(brazil.isFinished());
    QVERIFY(m_download->fetchCountry(kBrazil).isFinished());
    QCOMPARE(m_network->requestCount(m_brazilPath), 1);
}

void ListsDownloadTest::homesNewCountryIsBrought()
{
    aFileChangedByHandIsReplaced();
    QSignalSpy homeLists(m_download.get(), &ListsDownload::homeListsChanged);
    QTest::qWait(50);
    homeLists.clear();
    m_country = kBrazil;
    m_download->update();
    QVERIFY(m_network->answer(m_brazilPath, FakeHttpTransport::ok(m_india + '\n')));
    QTRY_COMPARE(homeLists.count(), 1);
}

void ListsDownloadTest::deletingAllDataTakesTheLists()
{
    aFileChangedByHandIsReplaced();
    QTest::qWait(50);
    const QFuture<void> brazil = m_download->fetchCountry(kBrazil);
    m_allowed = false;
    QVERIFY(m_download->removeAll());
    QVERIFY(brazil.isFinished());
    (void)m_network->answer(m_brazilPath, FakeHttpTransport::ok(m_india + '\n'));
    QTest::qWait(50);
    QVERIFY(QDir(m_folder->path()).isEmpty());

    // In use again, everything comes back.
    m_allowed = true;
    scriptHomeLists();
    m_network->script(m_songsPath, FakeHttpTransport::ok(m_songs));
    m_download->update();
    answerIndex();
    QTRY_VERIFY(isComplete());
}

void ListsDownloadTest::nothingIsWrittenWhileDataIsDeleted()
{
    m_download->update();
    answerIndex();
    QTRY_VERIFY(m_gate->waitForIdle(std::chrono::milliseconds(0)));
    QVERIFY(m_gate->closeAdmissions());
    QVERIFY(m_network->answer(m_dailyPath, FakeHttpTransport::ok(m_daily)));
    QTest::qWait(50);
    QVERIFY(!QFile::exists(local(QStringLiteral("daily.json"))));

    // The data stayed after all: the list comes after the wait.
    m_gate->reopen();
    m_network->script(m_dailyPath, FakeHttpTransport::ok(m_daily));
    m_clock->advance(milliseconds(ListsDownload::FirstRetryAfter));
    answerIndex();
    QTRY_COMPARE(contentOf(local(QStringLiteral("daily.json"))), m_daily);
}

void ListsDownloadTest::leftoversAreClearedAway()
{
    const QString leftover = local(QStringLiteral("daily-in.json.aBcDeF"));
    QVERIFY(writeFile(leftover, "half"));
    QVERIFY(writeFile(local(QStringLiteral("Settings.json")), "{}"));
    m_download->update();
    QTRY_COMPARE(m_network->waitingCount(kIndex), 1);
    QVERIFY(!QFile::exists(leftover));
    QVERIFY(QFile::exists(local(QStringLiteral("Settings.json"))));
}

QTEST_GUILESS_MAIN(ListsDownloadTest)
#include "tst_lists_download.moc"
