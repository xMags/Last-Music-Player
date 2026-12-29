#include <QObject>
#include <QString>
#include <QStringList>
#include <QTest>

#include <memory>
#include <optional>

#include "../core/PlayerFixture.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/lyrics/LyricsService.h"
#include "ui/player/LyricSweep.h"
#include "ui/player/LyricsViewModel.h"
#include "ui/player/SmoothPosition.h"

using lmp::core::PlayerController;
using lmp::core::Track;
using lmp::core::lyrics::LyricsResult;
using lmp::core::lyrics::LyricsService;
using lmp::ui::LyricsViewModel;
using lmp::ui::LyricSweep;

// The lyrics a song shows when nothing can be asked online: in Offline mode
// a song without saved lyrics has none ("missing"), while a source that
// would ask online still asks for an account or key ("unavailable").
class LyricsViewModelTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void offlineSourceShowsNoLyricsWithoutSavedOnes();
    void onlineSourceWithoutAccountAsksForOne();
    void savedLyricsShowInOfflineMode();
    void withoutSavedLyricsOfflineSourceStillShowsNoLyrics();
    void talkHasNoLyricsToAskFor();
    void timesOfAnotherVersionAreReplaced();
    void timesAreLeftOutWhenNoVersionFits();
    void newWordsShowAlsoWhenTheirTimesDoNotFit();
    void linesKeepToTheSongInAVideoWithTalking();
    void aLongQuietIsAWaitForItsLine();
    void theNextLineLightsBetweenTwoReports();
    void theLightMovesThroughTheWords();
    void theClockGoesOnBetweenReports();

private:
    [[nodiscard]] std::unique_ptr<LyricsViewModel> makeViewModel(std::optional<LyricsResult> saved, bool fetchesOnline,
                                                                 bool withSaved = true);
    void play(const QString& name);

    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<PlayerController> m_player;
    // No account or key: the service has nothing to ask in.
    std::unique_ptr<LyricsService> m_service;
    int m_fetches = 0;
    // The lengths asked for, by a source that answers with `m_versions`.
    QList<qint64> m_askedLengths;
    QList<LyricsResult> m_versions;
    std::unique_ptr<LyricsService> m_lengthAwareService;
};

namespace {

[[nodiscard]] LyricsResult timedLyrics(const QString& line, qint64 durationMs)
{
    LyricsResult result;
    result.found = true;
    result.plain = line;
    result.synced = {{0, line}};
    result.durationMs = durationMs;
    return result;
}

} // namespace

void LyricsViewModelTest::init()
{
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_player = m_fixture->makeController();
    m_fetches = 0;
    m_service = std::make_unique<LyricsService>(
        [this](const lmp::core::lyrics::LyricsQuery&) {
            ++m_fetches;
            return QtFuture::makeReadyValueFuture(lmp::core::Result<LyricsResult>(
                lmp::core::Failure::of(lmp::core::FailureKind::NotAvailable, QStringLiteral("no scope"))));
        },
        []() { return QString(); });
    m_askedLengths.clear();
    m_versions.clear();
    m_lengthAwareService = std::make_unique<LyricsService>(
        [this](const lmp::core::lyrics::LyricsQuery& query) {
            m_askedLengths.append(query.durationMs);
            const LyricsResult answer =
                m_versions.size() > 1 ? m_versions.takeFirst() : m_versions.constFirst();
            return QtFuture::makeReadyValueFuture(lmp::core::Result<LyricsResult>(answer));
        },
        []() { return QStringLiteral("melometa"); });
}

void LyricsViewModelTest::cleanup()
{
    m_lengthAwareService.reset();
    m_service.reset();
    m_player.reset();
    m_fixture.reset();
}

std::unique_ptr<LyricsViewModel> LyricsViewModelTest::makeViewModel(std::optional<LyricsResult> saved,
                                                                    bool fetchesOnline, bool withSaved)
{
    LyricsViewModel::SavedLyrics savedLyrics;
    if (withSaved) {
        savedLyrics = [saved](const Track&) { return QtFuture::makeReadyValueFuture(saved); };
    }
    return std::make_unique<LyricsViewModel>(*m_player, *m_service, std::move(savedLyrics),
                                             [fetchesOnline]() { return fetchesOnline; });
}

void LyricsViewModelTest::play(const QString& name)
{
    const QList<Track> songs = m_fixture->songs({name});
    m_player->playInContext(songs.first(), songs);
    settle();
}

void LyricsViewModelTest::offlineSourceShowsNoLyricsWithoutSavedOnes()
{
    const auto lyrics = makeViewModel(std::nullopt, false);
    play(QStringLiteral("Quiet"));
    QTRY_COMPARE(lyrics->state(), QStringLiteral("missing"));
    QCOMPARE(lyrics->songTitle(), QStringLiteral("Quiet"));
    QCOMPARE(m_fetches, 0);
}

void LyricsViewModelTest::onlineSourceWithoutAccountAsksForOne()
{
    const auto lyrics = makeViewModel(std::nullopt, true);
    play(QStringLiteral("Quiet"));
    QTRY_COMPARE(lyrics->state(), QStringLiteral("unavailable"));
    QCOMPARE(m_fetches, 0);
}

void LyricsViewModelTest::savedLyricsShowInOfflineMode()
{
    LyricsResult saved;
    saved.found = true;
    saved.source = QStringLiteral("saved");
    saved.plain = QStringLiteral("First line\nSecond line");
    const auto lyrics = makeViewModel(saved, false);
    play(QStringLiteral("Sung"));
    QTRY_COMPARE(lyrics->state(), QStringLiteral("plain"));
    QCOMPARE(lyrics->plain(), saved.plain);
}

void LyricsViewModelTest::withoutSavedLyricsOfflineSourceStillShowsNoLyrics()
{
    // No saved-lyrics reader at all: decided at once, with no wait.
    const auto lyrics = makeViewModel(std::nullopt, false, false);
    play(QStringLiteral("Quiet"));
    QCOMPARE(lyrics->state(), QStringLiteral("missing"));
}

void LyricsViewModelTest::talkHasNoLyricsToAskFor()
{
    const LyricsViewModel lyrics(*m_player, *m_lengthAwareService, {}, []() { return true; });
    m_player->playTrack(lmp::core::catalog::trackOfServiceId(QStringLiteral("episode:7-1a")).value_or(Track{}));
    settle();
    QTest::qWait(2 * LyricsViewModel::DebounceMs);
    QCOMPARE(lyrics.state(), QStringLiteral("idle"));
    QVERIFY(m_askedLengths.isEmpty());
}

void LyricsViewModelTest::timesOfAnotherVersionAreReplaced()
{
    m_versions = {timedLyrics(QStringLiteral("Album version"), 200000),
                  timedLyrics(QStringLiteral("Video version"), 240000)};
    const LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));
    QCOMPARE(lyrics.plain(), QStringLiteral("Album version"));

    m_fixture->audio.start(240.0);
    settle();
    QTRY_COMPARE(lyrics.plain(), QStringLiteral("Video version"));
    QCOMPARE(lyrics.state(), QStringLiteral("synced"));
    QCOMPARE(m_askedLengths.size(), 2);
    QCOMPARE(m_askedLengths.constLast(), 240000);
}

void LyricsViewModelTest::timesAreLeftOutWhenNoVersionFits()
{
    m_versions = {timedLyrics(QStringLiteral("Album version"), 200000)};
    const LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));

    m_fixture->audio.start(240.0);
    settle();
    QTRY_COMPARE(lyrics.state(), QStringLiteral("plain"));
    QCOMPARE(lyrics.activeLine(), -1);
    // Asked once more, then left alone.
    QTest::qWait(50);
    QCOMPARE(m_askedLengths.size(), 2);

    // The length turns out to fit after all: the times are back.
    m_fixture->audio.ready(201.0);
    settle();
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));
}

void LyricsViewModelTest::newWordsShowAlsoWhenTheirTimesDoNotFit()
{
    m_versions = {timedLyrics(QStringLiteral("Album version"), 200000),
                  timedLyrics(QStringLiteral("Third version"), 300000)};
    const LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));

    // What the screen reads each time it is told of a change.
    QString shown;
    connect(&lyrics, &LyricsViewModel::changed, this, [&shown, &lyrics]() { shown = lyrics.plain(); });
    m_fixture->audio.start(240.0);
    settle();
    QTRY_COMPARE(shown, QStringLiteral("Third version"));
    QCOMPARE(lyrics.state(), QStringLiteral("plain"));
}

void LyricsViewModelTest::linesKeepToTheSongInAVideoWithTalking()
{
    LyricsResult album = timedLyrics(QStringLiteral("First"), 200000);
    album.synced.append({10000, QStringLiteral("Second")});
    m_versions = {album};
    LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    // The video talks for 40 seconds before the song.
    lyrics.setTimeline(lmp::core::addon::SongTimeline({{0, 40000}}));
    m_fixture->audio.start(240.0);
    settle();
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));

    m_fixture->audio.position(45.0);
    QCOMPARE(lyrics.activeLine(), 0);
    m_fixture->audio.position(51.0);
    QCOMPARE(lyrics.activeLine(), 1);
    lyrics.seekToLine(1);
    QCOMPARE(m_fixture->audio.seeks.last(), 50.0);

    // Without it, times of the album fit no video.
    lyrics.setTimeline({});
    QTRY_COMPARE(lyrics.state(), QStringLiteral("plain"));
}

void LyricsViewModelTest::aLongQuietIsAWaitForItsLine()
{
    LyricsResult song = timedLyrics(QStringLiteral("First"), 200000);
    song.synced.append({30000, QStringLiteral("Second")});
    m_versions = {song};
    LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    m_fixture->audio.start(200.0);
    settle();
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));
    m_fixture->audio.paused();

    m_fixture->audio.position(0.5);
    QCOMPARE(lyrics.waitingLine(), -1);
    m_fixture->audio.position(20.0);
    QCOMPARE(lyrics.waitingLine(), 1);
    QVERIFY(lyrics.waitShare() > 0.5 && lyrics.waitShare() < 1.0);
    QCOMPARE(lyrics.waitLeftMs(), 10000);
    m_fixture->audio.position(30.0);
    QCOMPARE(lyrics.waitingLine(), -1);
    QCOMPARE(lyrics.activeLine(), 1);
}

void LyricsViewModelTest::theNextLineLightsBetweenTwoReports()
{
    LyricsResult song = timedLyrics(QStringLiteral("First"), 200000);
    song.synced.append({5000, QStringLiteral("Second")});
    m_versions = {song};
    LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    m_fixture->audio.start(200.0);
    settle();
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));

    m_fixture->audio.position(4.5);
    QCOMPARE(lyrics.activeLine(), 0);
    // No further report: the line lights on its own time.
    QTRY_COMPARE_WITH_TIMEOUT(lyrics.activeLine(), 1, 2000);
}

void LyricsViewModelTest::theLightMovesThroughTheWords()
{
    LyricsResult song = timedLyrics(QStringLiteral("paper lanterns"), 200000);
    song.synced[0].words = {{1000, 2000, 0, 5}, {2000, 4000, 6, 8}};
    m_versions = {song};
    LyricsViewModel lyrics(*m_player, *m_lengthAwareService);
    play(QStringLiteral("Sung"));
    m_fixture->audio.start(200.0);
    settle();
    QTRY_COMPARE(lyrics.state(), QStringLiteral("synced"));
    m_fixture->audio.paused();

    LyricSweep sweep;
    sweep.setLyrics(&lyrics);
    sweep.setLine(0);
    sweep.setText(QStringLiteral("paper lanterns"));
    sweep.setWidth(2000);

    m_fixture->audio.position(0.5);
    sweep.follow();
    QCOMPARE(sweep.row(), -1);

    m_fixture->audio.position(1.5);
    sweep.follow();
    QCOMPARE(sweep.row(), 0);
    QCOMPARE(sweep.share(), 0.5);
    const qreal firstRight = sweep.wordRight();

    m_fixture->audio.position(3.0);
    sweep.follow();
    QCOMPARE(sweep.share(), 0.5);
    QVERIFY(sweep.wordLeft() >= firstRight);

    // The same words at the other side, and wrapped onto a row of their own.
    sweep.setAlignedRight(true);
    sweep.follow();
    QVERIFY(qAbs(sweep.wordRight() - 2000) < 1.0);
    sweep.setAlignedRight(false);
    sweep.setWidth(firstRight + 10);
    sweep.follow();
    QVERIFY(sweep.row() >= 1);
    QVERIFY(qAbs(sweep.wordLeft()) < 1.0);
}

void LyricsViewModelTest::theClockGoesOnBetweenReports()
{
    lmp::ui::SmoothPosition position;
    QCOMPARE(position.now(), 0);
    position.report(1000, false);
    QTest::qWait(30);
    QCOMPARE(position.now(), 1000);

    position.report(1000, true);
    QTRY_VERIFY(position.now() >= 1050);
    // A report far behind is a seek and counts as it is.
    position.report(200, true);
    QVERIFY(position.now() < 900);
}

QTEST_MAIN(LyricsViewModelTest)
#include "tst_lyrics_view_model.moc"
