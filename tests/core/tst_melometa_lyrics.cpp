#include <QByteArray>
#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>
#include <QUrlQuery>

#include <memory>

#include "FakeHttpTransport.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaLyrics.h"

using lmp::core::FailureKind;
using lmp::core::lyrics::LyricsQuery;
using lmp::core::lyrics::LyricsResult;
using lmp::core::melometa::MelometaClient;
using lmp::core::melometa::MelometaLyrics;
using lmp::test::FakeHttpTransport;

namespace {

const QString kExact = QStringLiteral("/api/get");
const QString kSearch = QStringLiteral("/api/search");
constexpr int kNotFound = 404;

[[nodiscard]] LyricsQuery songOf(int seconds)
{
    LyricsQuery query;
    query.title = QStringLiteral("Sunrise");
    query.artist = QStringLiteral("Mira Sol");
    query.durationMs = seconds * 1000LL;
    return query;
}

struct Entry {
    QString title = QStringLiteral("Sunrise");
    QString artist = QStringLiteral("Mira Sol");
    int seconds = 200;
    QString words;
    bool timed = false;
    bool instrumental = false;
};

[[nodiscard]] QString quotedOrNull(const QString& text)
{
    return text.isEmpty() ? QStringLiteral("null") : QStringLiteral("\"%1\"").arg(text);
}

[[nodiscard]] QString entryJson(const Entry& entry)
{
    const QString times = entry.timed ? QStringLiteral("[00:01.50]") + entry.words : QString();
    return QStringLiteral(R"({"trackName":"%1","artistName":"%2","duration":%3.0,"instrumental":%4,)"
                          R"("plainLyrics":%5,"syncedLyrics":%6})")
        .arg(entry.title, entry.artist, QString::number(entry.seconds),
             entry.instrumental ? QStringLiteral("true") : QStringLiteral("false"), quotedOrNull(entry.words),
             quotedOrNull(times));
}

[[nodiscard]] FakeHttpTransport::Outcome one(const Entry& entry)
{
    return FakeHttpTransport::ok(entryJson(entry).toUtf8());
}

[[nodiscard]] FakeHttpTransport::Outcome many(const QList<Entry>& entries)
{
    QStringList list;
    for (const Entry& entry : entries) {
        list.append(entryJson(entry));
    }
    return FakeHttpTransport::ok(QStringLiteral("[%1]").arg(list.join(QLatin1Char(','))).toUtf8());
}

[[nodiscard]] FakeHttpTransport::Outcome none()
{
    return FakeHttpTransport::failed(FailureKind::NotFound, kNotFound);
}

} // namespace

// Lyrics from the free service: which version of a song is taken, and when
// its times are left out.
class MelometaLyricsTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void theExactSongNeedsOneRequest();
    void songsWithoutANameAreNotAskedFor();
    void aVeryLongSongIsAskedForWithoutItsLength();
    void searchFindsTheVersionOfTheRightLength();
    void timesOfAnotherLengthAreLeftOut();
    void otherSongsAndRecordingsAreRefused();
    void aTimedVersionReplacesPlainWords();
    void aRemasterIsTheSameRecording();
    void instrumentalsSaySo();
    void failuresAreNotTakenForMissingLyrics();

private:
    [[nodiscard]] MelometaLyrics::Outcome find(const LyricsQuery& query);
    [[nodiscard]] QString sent(const QString& path, const QString& parameter) const;

    std::unique_ptr<FakeHttpTransport> m_network;
    std::unique_ptr<MelometaClient> m_client;
    std::unique_ptr<MelometaLyrics> m_lyrics;
};

void MelometaLyricsTest::init()
{
    m_lyrics.reset();
    m_network = std::make_unique<FakeHttpTransport>();
    m_client = std::make_unique<MelometaClient>(MelometaClient::Transports{
        .musicBrainz = *m_network, .listenBrainz = *m_network, .wikimedia = *m_network, .lrclib = *m_network});
    m_lyrics = std::make_unique<MelometaLyrics>(*m_client);
}

MelometaLyrics::Outcome MelometaLyricsTest::find(const LyricsQuery& query)
{
    QFuture<MelometaLyrics::Outcome> answer = m_lyrics->find(query);
    if (!QTest::qWaitFor([&answer]() { return answer.isFinished(); })) {
        return lmp::core::Failure::of(FailureKind::Timeout, QStringLiteral("no answer"));
    }
    return answer.result();
}

QString MelometaLyricsTest::sent(const QString& path, const QString& parameter) const
{
    for (const lmp::core::net::HttpRequest& request : m_network->requests) {
        if (request.url.path() == path) {
            return QUrlQuery(request.url).queryItemValue(parameter, QUrl::FullyDecoded);
        }
    }
    return {};
}

void MelometaLyricsTest::theExactSongNeedsOneRequest()
{
    m_network->script(kExact, one({.words = QStringLiteral("la la"), .timed = true}));
    const auto answer = find(songOf(200));
    QVERIFY(answer);
    const LyricsResult& lyrics = answer.value();
    QVERIFY(lyrics.found);
    QCOMPARE(lyrics.plain, QStringLiteral("la la"));
    QCOMPARE(lyrics.synced.size(), 1);
    QCOMPARE(lyrics.synced.constFirst().timeMs, 1500);
    QCOMPARE(lyrics.durationMs, 200000);

    QCOMPARE(m_network->requests.size(), 1);
    QCOMPARE(m_network->requests.constFirst().url.host(), QStringLiteral("lrclib.net"));
    QCOMPARE(sent(kExact, QStringLiteral("track_name")), QStringLiteral("Sunrise"));
    QCOMPARE(sent(kExact, QStringLiteral("artist_name")), QStringLiteral("Mira Sol"));
    QCOMPARE(sent(kExact, QStringLiteral("duration")), QStringLiteral("200"));
}

void MelometaLyricsTest::songsWithoutANameAreNotAskedFor()
{
    LyricsQuery untitled = songOf(200);
    untitled.title.clear();
    LyricsQuery unknown = songOf(200);
    unknown.artist = QStringLiteral("Unknown Artist");
    for (const LyricsQuery& query : {untitled, unknown}) {
        const auto answer = find(query);
        QVERIFY(answer);
        QVERIFY(!answer.value().found);
    }
    QVERIFY(m_network->requests.isEmpty());
}

void MelometaLyricsTest::aVeryLongSongIsAskedForWithoutItsLength()
{
    m_network->script(kExact, one({.seconds = 4000, .words = QStringLiteral("la"), .timed = true}));
    QVERIFY(find(songOf(4000)));
    QVERIFY(sent(kExact, QStringLiteral("duration")).isEmpty());
}

void MelometaLyricsTest::searchFindsTheVersionOfTheRightLength()
{
    m_network->script(kExact, none());
    m_network->script(kSearch, many({{.seconds = 260, .words = QStringLiteral("video"), .timed = true},
                                     {.seconds = 203, .words = QStringLiteral("album"), .timed = true},
                                     {.seconds = 201, .words = QStringLiteral("untimed")}}));
    LyricsQuery query = songOf(200);
    query.title = QStringLiteral("Sunrise (feat. Asha Rao)");
    query.artist = QStringLiteral("Mira Sol, Asha Rao");
    const auto answer = find(query);
    QVERIFY(answer);
    QCOMPARE(answer.value().plain, QStringLiteral("album"));
    QCOMPARE(answer.value().synced.size(), 1);
    QCOMPARE(sent(kSearch, QStringLiteral("track_name")), QStringLiteral("Sunrise"));
    QCOMPARE(sent(kSearch, QStringLiteral("artist_name")), QStringLiteral("Mira Sol"));
}

void MelometaLyricsTest::timesOfAnotherLengthAreLeftOut()
{
    m_network->script(kExact, none());
    m_network->script(kSearch, many({{.seconds = 300, .words = QStringLiteral("long"), .timed = true},
                                     {.seconds = 210, .words = QStringLiteral("near"), .timed = true}}));
    const auto answer = find(songOf(200));
    QVERIFY(answer);
    QCOMPARE(answer.value().plain, QStringLiteral("near"));
    QVERIFY(answer.value().synced.isEmpty());
}

void MelometaLyricsTest::otherSongsAndRecordingsAreRefused()
{
    m_network->script(kExact, none());
    m_network->script(kSearch, many({{.title = QStringLiteral("Sunrise (Live)"), .words = QStringLiteral("live")},
                                     {.title = QStringLiteral("Sunrise Avenue"), .words = QStringLiteral("other")},
                                     {.artist = QStringLiteral("Someone Else"), .words = QStringLiteral("cover")}}));
    const auto answer = find(songOf(200));
    QVERIFY(answer);
    QVERIFY(!answer.value().found);
}

void MelometaLyricsTest::aTimedVersionReplacesPlainWords()
{
    m_network->script(kExact, one({.words = QStringLiteral("plain")}));
    m_network->script(kSearch, many({{.words = QStringLiteral("timed"), .timed = true}}));
    QCOMPARE(find(songOf(200)).value().synced.size(), 1);

    // Without a better one, or an answer, the plain words do.
    m_network->script(kExact, one({.words = QStringLiteral("plain")}));
    m_network->script(kSearch, many({}));
    QCOMPARE(find(songOf(200)).value().plain, QStringLiteral("plain"));
    m_network->script(kExact, one({.words = QStringLiteral("plain")}));
    m_network->script(kSearch, FakeHttpTransport::failed(FailureKind::Timeout));
    QCOMPARE(find(songOf(200)).value().plain, QStringLiteral("plain"));
}

void MelometaLyricsTest::aRemasterIsTheSameRecording()
{
    const QStringList titles{QStringLiteral("Sunrise - Remastered 2011"), QStringLiteral("Sunrise (2011 Remaster)")};
    for (const QString& title : titles) {
        m_network->requests.clear();
        m_network->script(kExact, none());
        m_network->script(kSearch, many({{.words = QStringLiteral("la"), .timed = true}}));
        LyricsQuery query = songOf(200);
        query.title = title;
        QVERIFY(find(query).value().found);
        QCOMPARE(sent(kSearch, QStringLiteral("track_name")), QStringLiteral("Sunrise"));
    }
}

void MelometaLyricsTest::instrumentalsSaySo()
{
    m_network->script(kExact, one({.instrumental = true}));
    const auto answer = find(songOf(200));
    QVERIFY(answer);
    QVERIFY(answer.value().instrumental);
    QVERIFY(!answer.value().found);
    QCOMPARE(m_network->requests.size(), 1);
}

void MelometaLyricsTest::failuresAreNotTakenForMissingLyrics()
{
    m_network->script(kExact, FakeHttpTransport::failed(FailureKind::Network));
    QVERIFY(!find(songOf(200)));
    m_network->script(kExact, none());
    m_network->script(kSearch, FakeHttpTransport::failed(FailureKind::Network));
    QVERIFY(!find(songOf(200)));
    m_network->script(kExact, none());
    m_network->script(kSearch, FakeHttpTransport::ok("<html>"));
    QCOMPARE(find(songOf(200)).failure().kind, FailureKind::InvalidResponse);
}

QTEST_GUILESS_MAIN(MelometaLyricsTest)
#include "tst_melometa_lyrics.moc"
