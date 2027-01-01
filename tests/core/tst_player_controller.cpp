#include <QObject>
#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "PlayerFixture.h"
#include "core/playback/PlaybackBackHistory.h"
#include "core/playback/QueueLength.h"
#include "core/playback/QueueShuffle.h"
#include "core/settings/SettingKeys.h"

using lmp::core::PlayerController;
using lmp::core::RepeatMode;
using lmp::core::Shuffle;
using lmp::core::Track;
namespace keys = lmp::core::settings::keys;

namespace {

// Starts `title` from the context of `titles` and lets it reach Playing.
void startPlaying(PlayerFixture& fixture, PlayerController& player, const QString& title, const QStringList& titles)
{
    player.playInContext(fixture.song(title), fixture.songs(titles));
    settle();
    fixture.audio.start();
}

} // namespace

// Transport and queue rules of the player controller. Preferences are in
// tst_player_preferences; broken songs, history and resolving in
// tst_player_controller_recovery.
class PlayerControllerTest : public QObject {
    Q_OBJECT

private slots:
    void previousIntoAChangedContextKeepsTheShuffleOrder();
    void playInContextStartsTheChosenSong();
    void playInContextPlaysInListOrderAndSavesShuffleOff();
    void playNextAndAddToQueueStartPlaybackWhenIdle();
    void playNextGoesFirstAndAddToQueueGoesLast();
    void aVeryLongListIsCutAroundTheChosenSong();
    void shuffleAndPlayShufflesAndSavesShuffleOn();
    void togglePlayPausesAndResumes();
    void aSongPausedWhileItLoadsStaysPaused();
    void closingWhileASongIsLookedUpIsSafe();
    void anotherSongStartsAfterAPauseWhileLoading();
    void autoplayLeavesASongTheListenerChoseAlone();
    void autoplayLeavesAPausedSongAlone();
    void togglePlayWithoutASongDoesNothing();
    void nextMovesOnAndWrapsWhenManual();
    void previousRestartsAfterThreeSeconds();
    void previousGoesBackWithinThreeSeconds();
    void previousUsesTheSongsPlayedBefore();
    void backHistoryKeepsTheLatestFifty();
    void seekMovesAndClampsToTheDuration();
    void clearUpcomingEmptiesTheVisibleQueue();
    void removeTracksTakesSongsOutOfTheQueueAndTheWayBack();
    void removeTracksResetsWhenTheCurrentSongGoes();
    void visibleQueueEditsChangeTheQueueOnly();
    void endOfSongAdvancesAndStopsAtTheEnd();
    void aRestoredSongAsksForMoreOnceItPlays();
    void sleepFadesTheOutputAndPausesOnlyOnce();
    void changingOrCancellingSleepRestoresTheUsersVolume();
    void sleepCancelsAPendingStart();
    void sleepAtEndCuesTheNextSongWithoutStartingIt();
    void sleepAtEndOverridesRepeatAndAutoplay();
    void aBrokenTrackCuedBySleepCannotRestartPlayback();
    void repeatOneReplaysOnAutomaticAdvanceOnly();
    void restoreShowsTheSongAndFirstPlayOpensItAtItsPoint();
    void restoreIsIgnoredWhileASongIsCurrent();
    void audioFormatFollowsTheOpenSong();
    void declaredFormatWinsOverThePlayers();
};

void PlayerControllerTest::playInContextStartsTheChosenSong()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy trackSpy(player.get(), &PlayerController::currentTrackChanged);

    player->playInContext(fixture.song(QStringLiteral("b")), fixture.songs({"a", "b", "c"}));
    settle();
    QCOMPARE(player->state(), PlayerController::State::Loading);
    QCOMPARE(trackSpy.count(), 1);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("b"));
    QCOMPARE(fixture.audio.opens.size(), 1);
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("b"));
    QVERIFY(fixture.audio.opens.last().autoplay);
    QCOMPARE(visibleTitles(*player), QStringList({"c"}));

    // The pause that means "ready" does not show while play is asked for.
    fixture.audio.ready();
    QCOMPARE(player->state(), PlayerController::State::Loading);
    QCOMPARE(player->durationSeconds(), 200.0);
    fixture.audio.playing();
    QCOMPARE(player->state(), PlayerController::State::Playing);
}

void PlayerControllerTest::playInContextPlaysInListOrderAndSavesShuffleOff()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->setShuffle(Shuffle::On);
    QVERIFY(fixture.settings.boolean(keys::ShuffleEnabled, false));

    player->playInContext(fixture.song(QStringLiteral("a")), fixture.songs({"a", "b", "c", "d"}));
    settle();
    QCOMPARE(player->shuffle(), Shuffle::Off);
    QVERIFY(!fixture.settings.boolean(keys::ShuffleEnabled, true));
    QCOMPARE(visibleTitles(*player), QStringList({"b", "c", "d"}));
}

void PlayerControllerTest::playNextAndAddToQueueStartPlaybackWhenIdle()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->playNext(fixture.songs({"x", "y"}));
    settle();
    QCOMPARE(player->currentTrack()->title, QStringLiteral("x"));
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("x"));
    QCOMPARE(visibleTitles(*player), QStringList({"y"}));

    PlayerFixture second;
    QVERIFY(second.ok());
    auto other = second.makeController();
    other->addToQueue(second.songs({"p", "q"}));
    settle();
    QCOMPARE(other->currentTrack()->title, QStringLiteral("p"));
    QCOMPARE(visibleTitles(*other), QStringList({"q"}));
}

void PlayerControllerTest::playNextGoesFirstAndAddToQueueGoesLast()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c"});
    QSignalSpy queueSpy(player.get(), &PlayerController::queueChanged);

    player->addToQueue(fixture.songs({"x"}));
    player->playNext(fixture.songs({"y"}));
    QCOMPARE(queueSpy.count(), 2);
    QCOMPARE(visibleTitles(*player), QStringList({"y", "x", "b", "c"}));
    QCOMPARE(fixture.audio.opens.size(), 1); // nothing new started

    // The user queue plays before the context.
    player->next();
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("y"));
}

void PlayerControllerTest::aVeryLongListIsCutAroundTheChosenSong()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QStringList titles;
    for (int number = 0; number < 12000; ++number) {
        titles.append(QString::number(number));
    }
    const QList<Track> list = fixture.songs(titles);

    player->playInContext(list.at(6000), list);
    settle();

    QCOMPARE(player->currentTrack()->title, QStringLiteral("6000"));
    const QList<Track>& queue = player->queue().state().contextQueue;
    QCOMPARE(queue.size(), lmp::core::LongestQueue);
    QCOMPARE(queue.constFirst().title, QStringLiteral("5500"));
    QCOMPARE(player->visibleQueue().constFirst().track.title, QStringLiteral("6001"));
}

void PlayerControllerTest::shuffleAndPlayShufflesAndSavesShuffleOn()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    constexpr std::uint32_t seed = 11;
    auto player = fixture.makeController(seed);
    const QList<Track> list = fixture.songs({"a", "b", "c", "d", "e", "f"});

    player->shuffleAndPlay(list);
    settle();
    // The first draw of the same generator picks the song that starts.
    const QList<qsizetype> order = lmp::core::shuffledIndices(list.size(), seededRandom(seed));
    QCOMPARE(player->currentTrack()->title, list.at(order.first()).title);
    QCOMPARE(player->shuffle(), Shuffle::On);
    QVERIFY(fixture.settings.boolean(keys::ShuffleEnabled, false));
    QStringList upcoming = visibleTitles(*player);
    QCOMPARE(upcoming.size(), 5);
    upcoming.append(player->currentTrack()->title);
    upcoming.sort();
    QCOMPARE(upcoming, QStringList({"a", "b", "c", "d", "e", "f"}));
}

void PlayerControllerTest::togglePlayPausesAndResumes()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});

    player->togglePlay();
    QCOMPARE(fixture.audio.pauseCalls, 1);
    fixture.audio.paused();
    QCOMPARE(player->state(), PlayerController::State::Paused);

    player->togglePlay();
    QCOMPARE(fixture.audio.playCalls, 1);
    fixture.audio.playing();
    QCOMPARE(player->state(), PlayerController::State::Playing);
    QCOMPARE(fixture.audio.opens.size(), 1);
}

void PlayerControllerTest::aSongPausedWhileItLoadsStaysPaused()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    fixture.resolver.deferred = true;
    auto player = fixture.makeController();
    QSignalSpy changes(player.get(), &PlayerController::waitingForSoundChanged);
    player->playTrack(fixture.song(QStringLiteral("a")));
    QVERIFY(player->playingOrStarting());

    player->togglePlay();
    QVERIFY(!player->playingOrStarting());
    QCOMPARE(changes.count(), 1);

    fixture.resolver.finish(0);
    QVERIFY(!fixture.audio.opens.last().autoplay);
    fixture.audio.ready();
    QCOMPARE(player->state(), PlayerController::State::Paused);
}

// The lookup then answers "cancelled" while the player is taken apart.
void PlayerControllerTest::closingWhileASongIsLookedUpIsSafe()
{
    PlayerFixture fixture;
    fixture.resolver.deferred = true;
    std::unique_ptr<PlayerController> player = fixture.makeController();
    const QList<Track> songs = fixture.songs({"One", "Two", "Three"});
    player->playInContext(songs.first(), songs);
    player.reset();
    QCOMPARE(fixture.resolver.calls, 1);
}

void PlayerControllerTest::anotherSongStartsAfterAPauseWhileLoading()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    fixture.resolver.deferred = true;
    auto player = fixture.makeController();
    player->playInContext(fixture.song(QStringLiteral("a")), fixture.songs({"a", "b"}));
    player->togglePlay();
    QSignalSpy changes(player.get(), &PlayerController::waitingForSoundChanged);

    // Still loading, so only this signal can tell that play is wanted again.
    player->next();

    QCOMPARE(player->state(), PlayerController::State::Loading);
    QVERIFY(player->playingOrStarting());
    QCOMPARE(changes.count(), 1);
}

void PlayerControllerTest::autoplayLeavesASongTheListenerChoseAlone()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("b"), {"a", "b"});
    fixture.audio.end();
    settle();
    QCOMPARE(player->state(), PlayerController::State::Paused);

    // The listener goes back before the related songs arrive: to the start
    // of the song that ended, then to the one before it.
    player->previous();
    player->previous();
    settle();
    const QString chosen = player->currentTrack()->title;
    QCOMPARE(player->state(), PlayerController::State::Loading);
    player->appendAutoplayTracks(fixture.songs({"related"}), true);
    settle();

    QCOMPARE(player->currentTrack()->title, chosen);
}

void PlayerControllerTest::autoplayLeavesAPausedSongAlone()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a"});
    fixture.audio.end();
    settle();

    // Played again and paused while autoplay was still looking for songs.
    player->togglePlay();
    fixture.audio.playing();
    player->togglePlay();
    fixture.audio.paused();
    player->appendAutoplayTracks(fixture.songs({"c"}), true);
    settle();
    QCOMPARE(player->currentTrack()->title, QStringLiteral("a"));
    QCOMPARE(player->state(), PlayerController::State::Paused);
}

void PlayerControllerTest::togglePlayWithoutASongDoesNothing()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->togglePlay();
    settle();
    QCOMPARE(player->state(), PlayerController::State::Idle);
    QVERIFY(fixture.audio.opens.isEmpty());
    QCOMPARE(fixture.audio.playCalls, 0);
}

void PlayerControllerTest::nextMovesOnAndWrapsWhenManual()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});

    player->next();
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("b"));
    fixture.audio.start();
    player->next(); // a manual step wraps round
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("a"));
}

void PlayerControllerTest::previousRestartsAfterThreeSeconds()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});
    player->next();
    settle();
    fixture.audio.start();
    fixture.audio.position(3.5);

    player->previous();
    settle();
    QCOMPARE(fixture.audio.seeks, QList<double>({0.0}));
    QCOMPARE(player->positionSeconds(), 0.0);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("b"));
    QCOMPARE(fixture.audio.opens.size(), 2);
}

void PlayerControllerTest::previousGoesBackWithinThreeSeconds()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c"});
    player->next();
    settle();
    fixture.audio.start();
    fixture.audio.position(3.0); // not more than 3 s

    player->previous();
    settle();
    QVERIFY(fixture.audio.seeks.isEmpty());
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("a"));
    QCOMPARE(visibleTitles(*player), QStringList({"b", "c"}));
}

void PlayerControllerTest::previousUsesTheSongsPlayedBefore()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c", "d", "e"});

    player->playVisibleQueueEntry(3); // e, jumping over b, c, d
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("e"));
    fixture.audio.start();

    // Back to where the jump came from, not to the song before e in the list.
    player->previous();
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("a"));
    QCOMPARE(visibleTitles(*player), QStringList({"b", "c", "d", "e"}));

    // With the history used up, Previous steps through the list (wrapping).
    fixture.audio.start();
    player->previous();
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("e"));
}

void PlayerControllerTest::backHistoryKeepsTheLatestFifty()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    QStringList names;
    for (int index = 0; index < 60; ++index) {
        names.append(QStringLiteral("song%1").arg(index));
    }
    const QList<Track> context = fixture.songs(names);
    lmp::core::PlaybackBackHistory history;
    lmp::core::QueueEngine queue = lmp::core::QueueEngine::create(context, 0);
    for (int index = 0; index < 55; ++index) {
        history.remember(context.at(index), queue);
    }
    QCOMPARE(history.size(), lmp::core::PlaybackBackHistory::Capacity);

    // The newest first; the five oldest were forgotten.
    for (int index = 54; index >= 5; --index) {
        const auto restored = history.restorePrevious(queue);
        QVERIFY(restored.has_value());
        QCOMPARE(restored->track.title, names.at(index));
    }
    QVERIFY(!history.restorePrevious(queue).has_value());
}

void PlayerControllerTest::seekMovesAndClampsToTheDuration()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a"});

    player->seek(42.5);
    QCOMPARE(fixture.audio.seeks.last(), 42.5);
    QCOMPARE(player->positionSeconds(), 42.5);
    player->seek(999.0);
    QCOMPARE(fixture.audio.seeks.last(), 200.0);
    player->seek(-3.0);
    QCOMPARE(fixture.audio.seeks.last(), 0.0);
}

void PlayerControllerTest::clearUpcomingEmptiesTheVisibleQueue()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c"});
    player->addToQueue(fixture.songs({"x"}));

    player->clearUpcoming();
    QVERIFY(player->visibleQueue().isEmpty());
    QCOMPARE(player->currentTrack()->title, QStringLiteral("a"));
    QCOMPARE(player->state(), PlayerController::State::Playing);
}

void PlayerControllerTest::removeTracksTakesSongsOutOfTheQueueAndTheWayBack()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c", "d"});
    player->next();
    settle();
    fixture.audio.start();
    player->addToQueue(fixture.songs({"x"}));
    QCOMPARE(visibleTitles(*player), QStringList({"x", "c", "d"}));

    const QStringList gone{"a", "c", "x"};
    const PlayerController::Removal removal =
        player->removeTracks([&gone](const Track& song) { return gone.contains(song.title); });
    QVERIFY(!removal.stoppedCurrent);
    QCOMPARE(removal.removedFromQueue, 2);
    QCOMPARE(visibleTitles(*player), QStringList({"d"}));
    QCOMPARE(player->currentTrack()->title, QStringLiteral("b"));
    QCOMPARE(player->state(), PlayerController::State::Playing);

    // The way back no longer leads to a, which was played before b.
    player->previous();
    settle();
    QVERIFY(lastOpenedTitle(fixture.audio) != QStringLiteral("a"));
}

void PlayerControllerTest::removeTracksResetsWhenTheCurrentSongGoes()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c"});

    const PlayerController::Removal removal =
        player->removeTracks([](const Track& song) { return song.title != QStringLiteral("c"); });
    QVERIFY(removal.stoppedCurrent);
    QCOMPARE(removal.removedFromQueue, 1);
    QVERIFY(!player->currentTrack());
    QVERIFY(player->visibleQueue().isEmpty());
    QCOMPARE(player->state(), PlayerController::State::Idle);
}

void PlayerControllerTest::visibleQueueEditsChangeTheQueueOnly()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c", "d"});
    player->addToQueue(fixture.songs({"x"}));
    QCOMPARE(visibleTitles(*player), QStringList({"x", "b", "c", "d"}));
    QSignalSpy queueSpy(player.get(), &PlayerController::queueChanged);
    const auto opens = fixture.audio.opens.size();

    const lmp::core::QueueEntry removed = player->visibleQueue().at(2);
    player->removeVisibleEntry(2);
    QCOMPARE(visibleTitles(*player), QStringList({"x", "b", "d"}));
    player->restoreVisibleEntry(2, removed);
    QCOMPARE(visibleTitles(*player), QStringList({"x", "b", "c", "d"}));
    player->moveVisibleEntry(3, lmp::core::QueueDirection::Previous);
    QCOMPARE(visibleTitles(*player), QStringList({"x", "b", "d", "c"}));
    player->commitVisibleOrder(fixture.songs({"c", "x", "b", "d"}));
    QCOMPARE(visibleTitles(*player), QStringList({"c", "x", "b", "d"}));
    QCOMPARE(queueSpy.count(), 4);

    // Rows outside the queue and edits that change nothing emit nothing.
    player->removeVisibleEntry(9);
    player->moveVisibleEntry(0, lmp::core::QueueDirection::Previous);
    player->restoreVisibleEntry(1, removed);
    QCOMPARE(queueSpy.count(), 4);

    // The current song plays on untouched.
    QCOMPARE(player->currentTrack()->title, QStringLiteral("a"));
    QCOMPARE(player->state(), PlayerController::State::Playing);
    QCOMPARE(fixture.audio.opens.size(), opens);
}

void PlayerControllerTest::sleepFadesTheOutputAndPausesOnlyOnce()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});
    player->setVolume(0.8);
    player->setSongGain(0.5);
    auto& timer = player->sleepTimer();
    timer.start(15);
    QCOMPARE(timer.remainingSeconds(), 900);
    fixture.clock.advance(890000);
    QCOMPARE(fixture.audio.volumes.last(), 0.4);
    fixture.clock.advance(5000);
    QCOMPARE(timer.remainingSeconds(), 5);
    QCOMPARE(fixture.audio.volumes.last(), 0.1);
    QCOMPARE(player->volume(), 0.8);
    fixture.clock.advance(5000);
    QCOMPARE(fixture.audio.pauseCalls, 1);
    QVERIFY(!timer.active());
    QCOMPARE(fixture.audio.volumes.last(), 0.4);
    fixture.audio.paused();
    player->togglePlay();
    fixture.audio.playing();
    fixture.clock.advance(60000);
    QCOMPARE(fixture.audio.pauseCalls, 1);
    QVERIFY(player->playingOrStarting());
}

void PlayerControllerTest::changingOrCancellingSleepRestoresTheUsersVolume()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a"});
    auto& timer = player->sleepTimer();
    timer.start(15);
    fixture.clock.advance(895000);
    player->setVolume(0.6);
    QCOMPARE(fixture.audio.volumes.last(), 0.15);
    timer.start(30);
    QCOMPARE(fixture.audio.volumes.last(), 0.6);
    fixture.clock.advance(5000);
    QCOMPARE(fixture.audio.pauseCalls, 0);
    fixture.clock.advance(1790000);
    player->setMuted(true);
    timer.cancel();
    QVERIFY(player->muted());
    QCOMPARE(fixture.audio.volumes.last(), 0.0);
    player->setMuted(false);
    QCOMPARE(fixture.audio.volumes.last(), 0.6);
    fixture.clock.advance(5000);
    QCOMPARE(fixture.audio.pauseCalls, 0);

    fixture.audio.paused();
    timer.start(45);
    fixture.clock.advance(2700000);
    QCOMPARE(fixture.audio.playCalls, 0);
    QVERIFY(!timer.active());
    timer.start(60);
    player->reset();
    QVERIFY(!timer.active());
}

void PlayerControllerTest::sleepCancelsAPendingStart()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    fixture.resolver.deferred = true;
    player->playTrack(fixture.song(QStringLiteral("a")));
    player->sleepTimer().start(15);
    fixture.clock.advance(900000);
    fixture.resolver.finish(0);
    settle();
    QVERIFY(fixture.audio.opens.isEmpty());
    QCOMPARE(player->state(), PlayerController::State::Paused);
    fixture.resolver.deferred = false;
    player->togglePlay();
    settle();
    QCOMPARE(fixture.audio.opens.size(), 1);
    QVERIFY(fixture.audio.opens.last().autoplay);

    // The source has arrived, but its audio player is still starting.
    player->sleepTimer().start(15);
    fixture.clock.advance(900000);
    fixture.audio.playing();
    QCOMPARE(player->state(), PlayerController::State::Paused);
}

void PlayerControllerTest::sleepAtEndCuesTheNextSongWithoutStartingIt()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c"});
    player->sleepTimer().stopAtEnd();
    player->next();
    settle();
    fixture.audio.start();
    QVERIFY(player->sleepTimer().stopsAtEnd());
    fixture.audio.end();
    settle();
    QVERIFY(!player->sleepTimer().active());
    QCOMPARE(player->currentTrack()->title, QStringLiteral("c"));
    QVERIFY(!fixture.audio.opens.last().autoplay);
    fixture.audio.ready();
    QCOMPARE(player->state(), PlayerController::State::Paused);
    player->togglePlay();
    QCOMPARE(fixture.audio.playCalls, 1);
}

void PlayerControllerTest::aBrokenTrackCuedBySleepCannotRestartPlayback()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    fixture.resolver.broken.insert(fixture.song(QStringLiteral("b")).filePath);
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b", "c"});
    player->sleepTimer().stopAtEnd();
    fixture.audio.end();
    settle();
    fixture.clock.advance(1000);
    settle();
    QCOMPARE(player->currentTrack()->title, QStringLiteral("b"));
    QVERIFY(!player->playingOrStarting());
    QCOMPARE(fixture.audio.opens.size(), 1);
}

void PlayerControllerTest::sleepAtEndOverridesRepeatAndAutoplay()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a"});
    player->setRepeatMode(RepeatMode::One);
    player->sleepTimer().stopAtEnd();
    fixture.audio.end();
    settle();
    QCOMPARE(player->repeatMode(), RepeatMode::One);
    QVERIFY(!fixture.audio.opens.last().autoplay);
    QCOMPARE(fixture.audio.playCalls, 0);
    QVERIFY(!player->sleepTimer().active());

    player->setRepeatMode(RepeatMode::Off);
    fixture.audio.start();
    player->sleepTimer().stopAtEnd();
    QSignalSpy extension(player.get(), &PlayerController::autoplayExtensionWanted);
    fixture.audio.end();
    settle();
    QCOMPARE(extension.count(), 0);
    QCOMPARE(player->state(), PlayerController::State::Paused);
    QVERIFY(!player->sleepTimer().active());
}

void PlayerControllerTest::endOfSongAdvancesAndStopsAtTheEnd()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy endedSpy(player.get(), &PlayerController::trackEnded);
    QSignalSpy extensionSpy(player.get(), &PlayerController::autoplayExtensionWanted);
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});

    fixture.audio.end();
    settle();
    QCOMPARE(endedSpy.count(), 1);
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("b"));
    fixture.audio.start();

    // Repeat off: the automatic step after the last song ends the queue.
    extensionSpy.clear();
    fixture.audio.end();
    settle();
    QCOMPARE(fixture.audio.opens.size(), 2);
    QCOMPARE(player->state(), PlayerController::State::Paused);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("b"));
    QCOMPARE(player->positionSeconds(), 200.0);
    QCOMPARE(extensionSpy.count(), 1);
    QCOMPARE(extensionSpy.first().first().toBool(), true);
}

void PlayerControllerTest::aRestoredSongAsksForMoreOnceItPlays()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy extension(player.get(), &PlayerController::autoplayExtensionWanted);
    const QList<Track> songs = fixture.songs({"a", "b"});
    player->restore(lmp::core::QueueEngine::create(songs, 0), songs.constFirst(), 0.0);
    settle();
    QCOMPARE(extension.count(), 0);

    player->togglePlay();
    settle();
    fixture.audio.start();
    QCOMPARE(player->state(), PlayerController::State::Playing);
    QCOMPARE(extension.count(), 1);

    // Fewer songs to go: there may be room for more.
    player->removeVisibleEntry(0);
    QCOMPARE(extension.count(), 2);
}

void PlayerControllerTest::repeatOneReplaysOnAutomaticAdvanceOnly()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    player->setRepeatMode(RepeatMode::One);
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});

    fixture.audio.end();
    settle();
    QCOMPARE(fixture.audio.opens.size(), 1); // the same source again
    QCOMPARE(fixture.audio.playCalls, 1);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("a"));
    QCOMPARE(player->positionSeconds(), 0.0);
    fixture.audio.playing();

    player->next(); // a manual step moves on
    settle();
    QCOMPARE(fixture.audio.opens.size(), 2);
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("b"));
}

void PlayerControllerTest::restoreShowsTheSongAndFirstPlayOpensItAtItsPoint()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy leftSpy(player.get(), &PlayerController::trackLeft);
    const QList<Track> songs = fixture.songs({"a", "b", "c"});
    player->restore(lmp::core::QueueEngine::create(songs, 1), songs.at(1), 75.0);

    QCOMPARE(player->currentTrack()->title, QStringLiteral("b"));
    QCOMPARE(player->state(), PlayerController::State::Idle);
    QCOMPARE(player->positionSeconds(), 75.0);
    QCOMPARE(player->durationSeconds(), 200.0);
    QCOMPARE(visibleTitles(*player), QStringList{QStringLiteral("c")});
    QVERIFY(fixture.audio.opens.isEmpty());
    QCOMPARE(fixture.resolver.calls, 0);
    QVERIFY(leftSpy.isEmpty()); // nothing was left

    player->togglePlay();
    settle();
    QCOMPARE(fixture.audio.opens.size(), 1);
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("b"));
    QCOMPARE(fixture.audio.opens.first().startAtSeconds, 75.0);
    QVERIFY(fixture.audio.opens.first().autoplay);
    fixture.audio.start();
    QCOMPARE(player->state(), PlayerController::State::Playing);

    player->next();
    settle();
    QCOMPARE(lastOpenedTitle(fixture.audio), QStringLiteral("c"));
}

void PlayerControllerTest::restoreIsIgnoredWhileASongIsCurrent()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    startPlaying(fixture, *player, QStringLiteral("a"), {"a", "b"});
    const QList<Track> other = fixture.songs({"x", "y"});
    player->restore(lmp::core::QueueEngine::create(other, 0), other.at(0), 40.0);
    QCOMPARE(player->currentTrack()->title, QStringLiteral("a"));
    QCOMPARE(visibleTitles(*player), QStringList{QStringLiteral("b")});
    QCOMPARE(player->state(), PlayerController::State::Playing);
}

void PlayerControllerTest::previousIntoAChangedContextKeepsTheShuffleOrder()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    // A song of playlist A was playing; then album B started, shuffled.
    const QList<Track> playlist = fixture.songs({"x"});
    lmp::core::PlaybackBackHistory history;
    history.remember(playlist.first(), lmp::core::QueueEngine::create(playlist, 0));
    lmp::core::QueueState album;
    album.contextQueue = fixture.songs({"p", "q", "r", "s"});
    album.contextIndex = 2;
    album.shuffle = true;
    album.shuffleOrder = {2, 0, 3, 1}; // r, p, s, q
    const auto restored = history.restorePrevious(lmp::core::QueueEngine::fromState(album));
    QVERIFY(restored.has_value());
    QCOMPARE(restored->track.title, QStringLiteral("x"));
    QVERIFY(restored->queue.state().shuffle);
    // The album's songs come after it in the order they were going to play.
    QStringList upcoming;
    for (const lmp::core::QueueEntry& entry : restored->queue.visibleQueue()) {
        upcoming.append(entry.track.title);
    }
    QCOMPARE(upcoming, QStringList({QStringLiteral("r"), QStringLiteral("p"), QStringLiteral("s"), QStringLiteral("q")}));
}

void PlayerControllerTest::audioFormatFollowsTheOpenSong()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();
    QSignalSpy changes(player.get(), &PlayerController::audioFormatChanged);

    lmp::platform::AudioFormat flac;
    flac.codec = lmp::platform::AudioCodec::Flac;
    flac.bitsPerSample = 24;
    flac.sampleRateHz = 96000;

    player->playInContext(fixture.song(QStringLiteral("a")), fixture.songs({"a", "b"}));
    settle();
    QVERIFY(!player->audioFormat().has_value());
    const quint64 first = fixture.audio.currentLoadId();
    fixture.audio.format(flac);
    fixture.audio.start();
    QCOMPARE(player->audioFormat(), std::optional(flac));
    QCOMPARE(changes.count(), 1);

    // The next song forgets it at once, and a late report for the old one is ignored.
    player->next();
    settle();
    QVERIFY(!player->audioFormat().has_value());
    QCOMPARE(changes.count(), 2);
    fixture.audio.formatFor(first, flac);
    QVERIFY(!player->audioFormat().has_value());

    fixture.audio.format(flac);
    QVERIFY(player->audioFormat().has_value());
    player->reset();
    QVERIFY(!player->audioFormat().has_value());
}

void PlayerControllerTest::declaredFormatWinsOverThePlayers()
{
    PlayerFixture fixture;
    QVERIFY(fixture.ok());
    auto player = fixture.makeController();

    // 24-bit ALAC, which the player reports by its general 16-bit header.
    lmp::platform::AudioFormat declared;
    declared.codec = lmp::platform::AudioCodec::Alac;
    declared.bitsPerSample = 24;
    declared.sampleRateHz = 48000;
    fixture.resolver.declared = declared;
    lmp::platform::AudioFormat reported;
    reported.codec = lmp::platform::AudioCodec::Other;
    reported.bitsPerSample = 16;
    reported.sampleRateHz = 48000;
    reported.channels = 2;

    lmp::core::Track song;
    song.title = QStringLiteral("Remote");
    song.sourceUrl = QStringLiteral("https://music.example.test/t/remote");
    player->playInContext(song, {song});
    settle();
    QVERIFY(!player->audioFormat().has_value());
    fixture.audio.format(reported);
    lmp::platform::AudioFormat expected = declared;
    expected.channels = 2;
    QCOMPARE(player->audioFormat(), std::optional(expected));

    // A player that names no format leaves what the service said.
    player->playInContext(song, {song});
    settle();
    QVERIFY(!player->audioFormat().has_value());
    fixture.audio.start();
    QCOMPARE(player->audioFormat(), std::optional(declared));

    // A song on this PC has only the player's word.
    player->playInContext(fixture.song(QStringLiteral("a")), fixture.songs({"a"}));
    settle();
    fixture.audio.format(reported);
    QCOMPARE(player->audioFormat(), std::optional(reported));
}

QTEST_GUILESS_MAIN(PlayerControllerTest)

#include "tst_player_controller.moc"
