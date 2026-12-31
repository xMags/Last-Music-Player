#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTest>

#include "core/model/Track.h"
#include "core/playback/QueueEngine.h"
#include "core/playback/QueueTrackIdentity.h"
#include "core/playback/QueueShuffle.h"
#include "core/playback/QueueSnapshot.h"
#include "core/playback/QueueTrackIdentity.h"
#include "core/playback/QueueTypes.h"

#include <optional>

using lmp::core::AdvanceTrigger;
using lmp::core::QueueAdvance;
using lmp::core::QueueDirection;
using lmp::core::QueueEngine;
using lmp::core::QueueEntry;
using lmp::core::QueueEntryKind;
using lmp::core::QueueRandom;
using lmp::core::QueueSnapshot;
using lmp::core::QueueSnapshotLimits;
using lmp::core::QueueState;
using lmp::core::RepeatMode;
using lmp::core::Shuffle;
using lmp::core::Track;

namespace {

constexpr AdvanceTrigger kManual = AdvanceTrigger::Manual;
constexpr AdvanceTrigger kAutomatic = AdvanceTrigger::Automatic;
constexpr QueueDirection kNext = QueueDirection::Next;
constexpr QueueDirection kEarlier = QueueDirection::Previous;

// A remote song whose server id is `id`, shaped like the test songs of the
// original suite.
Track track(const QString& id)
{
    Track song;
    song.remoteId = id;
    song.sourceKind = QStringLiteral("remote");
    song.sourceTag = QStringLiteral("tag-a");
    song.title = id;
    song.artist = QStringLiteral("Artist");
    song.durationSeconds = 60;
    song.sourceUrl = id;
    song.streamUrl = id;
    return song;
}

QList<Track> tracks(const QStringList& ids)
{
    QList<Track> list;
    for (const QString& id : ids) {
        list.append(track(id));
    }
    return list;
}

// t0 .. t(count-1).
QList<Track> numberedTracks(int count)
{
    QList<Track> list;
    for (int index = 0; index < count; ++index) {
        list.append(track(QStringLiteral("t%1").arg(index)));
    }
    return list;
}

QStringList ids(const QList<QueueEntry>& entries)
{
    QStringList list;
    for (const QueueEntry& entry : entries) {
        list.append(entry.track.remoteId);
    }
    return list;
}

QStringList ids(const QList<Track>& list)
{
    QStringList result;
    for (const Track& song : list) {
        result.append(song.remoteId);
    }
    return result;
}

QStringList autoplayIds(const QueueEngine& queue)
{
    QStringList list;
    for (const QueueEntry& entry : queue.visibleQueue()) {
        if (entry.autoplay) {
            list.append(entry.track.remoteId);
        }
    }
    return list;
}

// Plays t0 with t1 and t2 after it, "u" queued by hand, and r0 to r2 from autoplay.
QueueEngine queueWithAutoplay()
{
    return QueueEngine::create(numberedTracks(3), 0, tracks({QStringLiteral("u")}))
        .appendAutoplayTracks(tracks({QStringLiteral("r0"), QStringLiteral("r1"), QStringLiteral("r2")}));
}

QString idOf(const std::optional<Track>& song)
{
    return song ? song->remoteId : QString();
}

QueueRandom constant(double value)
{
    return [value]() { return value; };
}

Track localFile(const QString& path)
{
    Track song;
    song.sourceKind = QStringLiteral("local");
    song.filePath = path;
    song.title = path;
    return song;
}

} // namespace

class QueueEngineTest : public QObject {
    Q_OBJECT

private slots:
    void withoutTracksDropsEverywhereButTheCurrentSong();
    void withoutTracksKeepsTheShuffledPlayOrder();
    // One slot per case of the original suite, in its order.
    void explicitQueuePlaysBeforePlaybackContextAndSurvivesContextChanges();
    void naturalEndStopsWhenRepeatIsOffWhileManualNextWraps();
    void queueEntriesCanMoveRemoveAndAcceptDeduplicatedAutoplayTracks();
    void shuffleExposesItsStableOrderAndKeepsThatOrderAfterAnEdit();
    void shuffleKeepsEveryUnplayedContextTrackReachable();
    void shuffledEditsKeepWhatWasPlayedInPlayOrder();
    void removedQueueEntriesRestoreAtASafePositionWithoutDuplicatingLaterChanges();
    void aSnapshotKeepsEveryUpcomingSongOfALongQueueAndTrimsOnlyPlayedOnes();
    void aShuffledQueueRestoresInTheOrderItWasGoingToPlay();
    void aFallbackSnapshotIsABoundedWindowAroundTheCurrentSong();
    void aSnapshotWithNoCurrentSongKeepsTheQueueFromItsStart();
    void anEditWithNoCurrentSongKeepsTheRest();
    void aSongMovedAmongTheQueuedOnesPushesNoneOut();
    void theCurrentSongQueuedAgainCanBeMoved();

    // Additional cases for behaviour the original suite does not reach.
    void autoplaysSongsAreAPartOfTheirOwn();
    void aSongBelongsToThePartItIsMovedTo();
    void shuffleKeepsAutoplaysSongsLast();
    void autoplaysSongsAreKnownAfterARestart();
    void anUndoneRemovalGoesBackToItsPart();
    void localFilesUseTheirPathAsIdentity();
    void repeatAllWrapsTheVisibleQueue();
    void upcomingCountFollowsThePlayOrder();
    void emptyQueueEndsAndIgnoresEdits();
    void fromStateDropsAShuffleOrderThatIsNotAPermutation();
    void generatorOutsideItsRangeStillShufflesEveryIndex();
    void snapshotJsonRoundTrip();
    void malformedSnapshotJsonFallsBack();
    void aRemoteListReplacesOnlyTheSongsItSaw();
    void anEmptyRemoteListClearsEverything();
};

void QueueEngineTest::explicitQueuePlaysBeforePlaybackContextAndSurvivesContextChanges()
{
    QueueEngine core = QueueEngine::create(tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}), 0);
    core = core.appendUserQueue(tracks({QStringLiteral("x"), QStringLiteral("y")}));
    core = core.insertPlayNext(tracks({QStringLiteral("z")}));
    QCOMPARE(ids(core.visibleQueue()),
             QStringList({QStringLiteral("z"), QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("b"),
                          QStringLiteral("c")}));
    const QueueAdvance first = core.advance(kNext, kManual);
    QCOMPARE(idOf(first.track), QStringLiteral("z"));
    const QueueAdvance second = first.queue.advance(kNext, kAutomatic);
    QCOMPARE(idOf(second.track), QStringLiteral("x"));
    const QueueEngine context = QueueEngine::create(tracks({QStringLiteral("new"), QStringLiteral("later")}), 0,
                                                    second.queue.state().userQueue);
    QCOMPARE(ids(context.visibleQueue()), QStringList({QStringLiteral("y"), QStringLiteral("later")}));
}

void QueueEngineTest::naturalEndStopsWhenRepeatIsOffWhileManualNextWraps()
{
    const QueueEngine core = QueueEngine::create(tracks({QStringLiteral("a"), QStringLiteral("b")}), 1);
    QCOMPARE(core.advance(kNext, kAutomatic).ended, true);
    QCOMPARE(idOf(core.advance(kNext, kManual).track), QStringLiteral("a"));
    const QueueEngine repeatAll = core.withRepeatMode(RepeatMode::All);
    QCOMPARE(idOf(repeatAll.advance(kNext, kAutomatic).track), QStringLiteral("a"));
    const QueueEngine repeatOne = core.withRepeatMode(RepeatMode::One);
    QCOMPARE(idOf(repeatOne.advance(kNext, kAutomatic).track), QStringLiteral("b"));
    QCOMPARE(idOf(repeatOne.advance(kNext, kManual).track), QStringLiteral("a"));
}

void QueueEngineTest::queueEntriesCanMoveRemoveAndAcceptDeduplicatedAutoplayTracks()
{
    QueueEngine core = QueueEngine::create(tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}), 0,
                                           tracks({QStringLiteral("x")}));
    core = core.moveVisibleEntry(2, kEarlier);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("x"), QStringLiteral("c"), QStringLiteral("b")}));
    core = core.removeVisibleEntry(0);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("c"), QStringLiteral("b")}));
    core = core.appendAutoplayTracks(tracks({QStringLiteral("c"), QStringLiteral("radio1"), QStringLiteral("radio2")}));
    QCOMPARE(ids(core.state().contextQueue),
             QStringList({QStringLiteral("a"), QStringLiteral("c"), QStringLiteral("b"), QStringLiteral("radio1"),
                          QStringLiteral("radio2")}));
}

void QueueEngineTest::shuffleExposesItsStableOrderAndKeepsThatOrderAfterAnEdit()
{
    QueueEngine core = QueueEngine::create(
        tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}), 0, {},
        Shuffle::On, RepeatMode::Off, constant(0.999));
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}));
    core = core.moveVisibleEntry(2, kEarlier);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("c")}));
    core = core.removeVisibleEntry(0);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("d"), QStringLiteral("c")}));
}

void QueueEngineTest::shuffleKeepsEveryUnplayedContextTrackReachable()
{
    const QueueEngine core = QueueEngine::create(
        tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")}), 2, {},
        Shuffle::Off, RepeatMode::Off, constant(0));
    const QueueEngine shuffled = core.withShuffle(Shuffle::On, constant(0));
    // The current track must anchor the shuffle traversal.
    QCOMPARE(shuffled.state().shuffleOrder.value(0, -1), 2);
    QStringList seen;
    QueueEngine next = shuffled;
    while (true) {
        const QueueAdvance result = next.advance(kNext, kAutomatic, constant(0));
        if (!result.track) {
            break;
        }
        seen.append(result.track->remoteId);
        next = result.queue;
    }
    QCOMPARE(seen, QStringList({QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("a")}));

    const QueueEngine unshuffled = next.withShuffle(Shuffle::Off, constant(0));
    QCOMPARE(unshuffled.state().shuffle, false);
    QCOMPARE(unshuffled.state().shuffleOrder.size(), 0);
}

void QueueEngineTest::removedQueueEntriesRestoreAtASafePositionWithoutDuplicatingLaterChanges()
{
    QueueEngine core = QueueEngine::create(tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}), 0,
                                           tracks({QStringLiteral("x")}));
    const QueueEntry user = core.visibleQueue().at(0);
    core = core.removeVisibleEntry(0);
    core = core.restoreVisibleEntry(99, user);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("x"), QStringLiteral("b"), QStringLiteral("c")}));

    const QueueEntry context = core.visibleQueue().at(1);
    core = core.removeVisibleEntry(1);
    core = core.restoreVisibleEntry(1, context);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("x"), QStringLiteral("b"), QStringLiteral("c")}));
    QCOMPARE(core.restoreVisibleEntry(0, context), core);

    const QueueEngine shuffled = QueueEngine::create(
        tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}), 0, {}, Shuffle::On, RepeatMode::Off,
        constant(0.999));
    const QueueEntry removed = shuffled.visibleQueue().at(0);
    const QueueEngine restored = shuffled.removeVisibleEntry(0).restoreVisibleEntry(-5, removed);
    const QStringList restoredIds = ids(restored.visibleQueue());
    QCOMPARE(QSet<QString>(restoredIds.cbegin(), restoredIds.cend()),
             QSet<QString>({QStringLiteral("b"), QStringLiteral("c")}));
}

void QueueEngineTest::aSnapshotKeepsEveryUpcomingSongOfALongQueueAndTrimsOnlyPlayedOnes()
{
    const QueueEngine core = QueueEngine::create(numberedTracks(500), 120);
    QueueSnapshotLimits limits;
    limits.played = 50;
    const QueueSnapshot snapshot = core.snapshot(limits);
    QCOMPARE(snapshot.contextQueue.size(), 50 + 1 + 379);
    QCOMPARE(snapshot.contextQueue.at(snapshot.contextIndex).remoteId, QStringLiteral("t120"));
    QCOMPARE(snapshot.contextQueue.first().remoteId, QStringLiteral("t70"));
    QCOMPARE(snapshot.contextQueue.last().remoteId, QStringLiteral("t499"));
}

void QueueEngineTest::aShuffledQueueRestoresInTheOrderItWasGoingToPlay()
{
    // A Park-Miller generator, so the shuffle is the same on every run.
    qint64 seed = 7;
    const QueueRandom random = [&seed]() {
        seed = (seed * 16807) % 2147483647;
        return static_cast<double>(seed) / 2147483647.0;
    };
    const QueueEngine core = QueueEngine::create(numberedTracks(30), 0, {}, Shuffle::On, RepeatMode::Off, random);
    // As in the original case, only the shuffle draws from the seeded
    // generator; the steps use the default one and never need it.
    const QueueEngine played = core.advance(kNext, kAutomatic).queue.advance(kNext, kAutomatic).queue;
    const QStringList upcoming = ids(played.visibleQueue());

    const QueueEngine restored =
        QueueEngine::restored(played.snapshot(QueueSnapshotLimits{}), Shuffle::On, RepeatMode::Off);
    QCOMPARE(restored.state().shuffle, true);
    QCOMPARE(idOf(restored.currentContextTrack()), idOf(played.currentContextTrack()));
    QCOMPARE(ids(restored.visibleQueue()), upcoming);
    QueueAdvance next = restored.advance(kNext, kAutomatic);
    QCOMPARE(idOf(next.track), upcoming.value(0));
    next = next.queue.advance(kNext, kAutomatic);
    QCOMPARE(idOf(next.track), upcoming.value(1));
}

void QueueEngineTest::aFallbackSnapshotIsABoundedWindowAroundTheCurrentSong()
{
    QList<Track> userTracks;
    for (const Track& song : numberedTracks(80)) {
        userTracks.append(track(QStringLiteral("u-") + song.remoteId));
    }
    const QueueEngine core = QueueEngine::create(numberedTracks(500), 300).appendUserQueue(userTracks);
    QueueSnapshotLimits limits;
    limits.played = 50;
    limits.upcoming = 150;
    limits.user = 50;
    const QueueSnapshot snapshot = core.snapshot(limits);
    QCOMPARE(snapshot.contextQueue.size(), 201);
    QCOMPARE(snapshot.contextQueue.at(snapshot.contextIndex).remoteId, QStringLiteral("t300"));
    QCOMPARE(snapshot.contextQueue.first().remoteId, QStringLiteral("t250"));
    QCOMPARE(snapshot.contextQueue.last().remoteId, QStringLiteral("t450"));
    QCOMPARE(snapshot.userQueue.size(), 50);
}

void QueueEngineTest::aSnapshotWithNoCurrentSongKeepsTheQueueFromItsStart()
{
    QueueState state = QueueEngine::create(numberedTracks(5), 0).state();
    state.contextIndex = -1;
    const QueueSnapshot snapshot = QueueEngine::fromState(state).snapshot(QueueSnapshotLimits{});
    QCOMPARE(snapshot.contextIndex, -1);
    QCOMPARE(ids(snapshot.contextQueue),
             QStringList({QStringLiteral("t0"), QStringLiteral("t1"), QStringLiteral("t2"), QStringLiteral("t3"),
                          QStringLiteral("t4")}));

    const QueueEngine restored = QueueEngine::restored(snapshot, Shuffle::Off, RepeatMode::Off);
    QCOMPARE(ids(restored.visibleQueue()), ids(snapshot.contextQueue));
}

// A song queued by hand plays, with nothing but autoplay's songs after it.
void QueueEngineTest::anEditWithNoCurrentSongKeepsTheRest()
{
    const QueueEngine queue = QueueEngine().appendAutoplayTracks(numberedTracks(3));
    QCOMPARE(ids(queue.removeVisibleEntry(1).visibleQueue()), QStringList({"t0", "t2"}));
    QCOMPARE(ids(queue.moveVisibleEntryTo(2, 0).visibleQueue()), QStringList({"t2", "t0", "t1"}));
}

void QueueEngineTest::aSongMovedAmongTheQueuedOnesPushesNoneOut()
{
    const QueueEngine queue = QueueEngine::create(numberedTracks(3), 0, tracks({"u", "t0"}));
    const QueueEngine moved = queue.moveVisibleEntryTo(3, 0);
    QCOMPARE(ids(moved.visibleQueue()), QStringList({"t2", "u", "t0", "t1"}));
    QCOMPARE(ids(moved.state().userQueue), QStringList({"t2", "u", "t0"}));
}

void QueueEngineTest::theCurrentSongQueuedAgainCanBeMoved()
{
    const QueueEngine queue = QueueEngine::create(numberedTracks(3), 0, tracks({"t0"}));
    QCOMPARE(ids(queue.moveVisibleEntryTo(0, 1).visibleQueue()), QStringList({"t1", "t0", "t2"}));
}

void QueueEngineTest::autoplaysSongsAreAPartOfTheirOwn()
{
    const QueueEngine queue = queueWithAutoplay();
    QCOMPARE(ids(queue.visibleQueue()), QStringList({"u", "t1", "t2", "r0", "r1", "r2"}));
    QCOMPARE(autoplayIds(queue), QStringList({"r0", "r1", "r2"}));

    // Turned off, only its upcoming songs go; cleared, only the listener's.
    QCOMPARE(ids(queue.withoutUpcomingAutoplay().visibleQueue()), QStringList({"u", "t1", "t2"}));
    const QueueEngine cleared = queue.withoutUpcomingOwn();
    QCOMPARE(ids(cleared.visibleQueue()), QStringList({"r0", "r1", "r2"}));
    QCOMPARE(autoplayIds(cleared), QStringList({"r0", "r1", "r2"}));
    QCOMPARE(idOf(cleared.currentContextTrack()), QStringLiteral("t0"));

    // One that plays stays the current song.
    const QueueEngine playing = cleared.advance(kNext, kAutomatic).queue;
    const QueueEngine alone = playing.withoutUpcomingAutoplay();
    QCOMPARE(idOf(alone.currentContextTrack()), QStringLiteral("r0"));
    QVERIFY(alone.visibleQueue().isEmpty());

    // Going round, the queue has one part; turned off, autoplay's songs still go.
    const QueueEngine round = queue.withRepeatMode(RepeatMode::All);
    QVERIFY(autoplayIds(round).isEmpty());
    QCOMPARE(ids(round.withoutUpcomingAutoplay().visibleQueue()), QStringList({"u", "t1", "t2"}));

    // The songs of a mix are the listener's own.
    QVERIFY(autoplayIds(QueueEngine::create(numberedTracks(1), 0).appendContextTracks(tracks({"m"}))).isEmpty());
}

void QueueEngineTest::aSongBelongsToThePartItIsMovedTo()
{
    const QueueEngine queue = queueWithAutoplay();
    const QueueEngine kept = queue.moveVisibleEntryTo(4, 1);
    QCOMPARE(ids(kept.visibleQueue()), QStringList({"u", "r1", "t1", "t2", "r0", "r2"}));
    QCOMPARE(autoplayIds(kept), QStringList({"r0", "r2"}));

    const QueueEngine given = queue.moveVisibleEntryTo(0, 4);
    QCOMPARE(ids(given.visibleQueue()), QStringList({"t1", "t2", "r0", "r1", "u", "r2"}));
    QCOMPARE(autoplayIds(given), QStringList({"r0", "r1", "u", "r2"}));
    QVERIFY(given.state().userQueue.isEmpty());

    // One step over the border changes sides without passing another song.
    const QueueEngine up = queue.moveVisibleEntry(3, kEarlier);
    QCOMPARE(ids(up.visibleQueue()), ids(queue.visibleQueue()));
    QCOMPARE(autoplayIds(up), QStringList({"r1", "r2"}));
    QCOMPARE(autoplayIds(up.moveVisibleEntry(3, kNext)), QStringList({"r0", "r1", "r2"}));
}

void QueueEngineTest::shuffleKeepsAutoplaysSongsLast()
{
    const QueueEngine queue = queueWithAutoplay().withShuffle(Shuffle::On, constant(0));
    QCOMPARE(autoplayIds(queue).size(), 3);
    QCOMPARE(queue.visibleQueue().size(), 6);
    QCOMPARE(ids(queue.withoutUpcomingAutoplay().visibleQueue()).size(), 3);
}

void QueueEngineTest::autoplaysSongsAreKnownAfterARestart()
{
    const QueueEngine queue = queueWithAutoplay();
    const QueueSnapshot saved = QueueSnapshot::fromJson(queue.snapshot({}).toJson());
    const QueueEngine restored = QueueEngine::restored(saved, Shuffle::Off, RepeatMode::Off);
    QCOMPARE(autoplayIds(restored), QStringList({"r0", "r1", "r2"}));

    // A window that ends before its songs keeps none of their marks.
    QVERIFY(queue.snapshot({.upcoming = 1}).autoplayIdentities.isEmpty());
}

void QueueEngineTest::anUndoneRemovalGoesBackToItsPart()
{
    const QueueEngine queue = queueWithAutoplay();
    const QueueEntry fromAutoplay = queue.visibleQueue().at(4);
    QCOMPARE(queue.removeVisibleEntry(4).restoreVisibleEntry(4, fromAutoplay), queue);

    // The listener's own songs have moved on meanwhile: theirs stays theirs.
    const QueueEntry own = queue.visibleQueue().at(2);
    const QueueEngine later = queue.removeVisibleEntry(2).removeVisibleEntry(0).restoreVisibleEntry(4, own);
    QCOMPARE(ids(later.visibleQueue()), QStringList({"t1", "t2", "r0", "r1", "r2"}));
    QCOMPARE(autoplayIds(later), QStringList({"r0", "r1", "r2"}));
}

void QueueEngineTest::localFilesUseTheirPathAsIdentity()
{
    const Track first = localFile(QStringLiteral("D:\\Music\\one.flac"));
    const Track second = localFile(QStringLiteral("D:\\Music\\two.flac"));
    const Track noPath = localFile(QString());
    QCOMPARE(lmp::core::queueTrackIdentity(first), QStringLiteral("local|D:\\Music\\one.flac"));
    QCOMPARE(lmp::core::queueTrackIdentity(noPath), QString());
    lmp::core::Track found;
    found.sourceKind = QStringLiteral("remote");
    QCOMPARE(lmp::core::queueTrackIdentity(found), QString());
    found.sourceUrl = QStringLiteral("https://example.test/recording/1");
    QCOMPARE(lmp::core::queueTrackIdentity(found), QStringLiteral("remote|https://example.test/recording/1"));
    // A local path and a server id with the same text are different songs.
    const Track remoteTwin = track(first.filePath);
    QVERIFY(lmp::core::queueTrackIdentity(remoteTwin) != lmp::core::queueTrackIdentity(first));

    const QueueEngine core = QueueEngine::create({first, second, first, noPath}, 0, {first, remoteTwin});
    QCOMPARE(core.state().contextQueue, QList<Track>({first, second}));
    QCOMPARE(core.state().userQueue, QList<Track>({first, remoteTwin}));
    QCOMPARE(core.appendAutoplayTracks({second}), core);
}

void QueueEngineTest::repeatAllWrapsTheVisibleQueue()
{
    const QueueEngine core =
        QueueEngine::create(tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c")}), 1)
            .withRepeatMode(RepeatMode::All);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("c"), QStringLiteral("a")}));
    QCOMPARE(core.upcomingCount(), 1);
    // A manual previous from the first song wraps to the last.
    QCOMPARE(idOf(QueueEngine::create(tracks({QStringLiteral("a"), QStringLiteral("b")}), 0)
                      .advance(QueueDirection::Previous, kManual)
                      .track),
             QStringLiteral("b"));
}

void QueueEngineTest::upcomingCountFollowsThePlayOrder()
{
    const QueueEngine plain = QueueEngine::create(numberedTracks(4), 1, tracks({QStringLiteral("x")}));
    QCOMPARE(plain.upcomingCount(), 1 + 2);
    // With 0.999 the order stays 0 1 2 3 after the anchor, so from index 1
    // the play order is 1 0 2 3: three songs to come.
    const QueueEngine shuffled =
        QueueEngine::create(numberedTracks(4), 1, {}, Shuffle::On, RepeatMode::Off, constant(0.999));
    QCOMPARE(shuffled.state().shuffleOrder, QList<qsizetype>({1, 0, 2, 3}));
    QCOMPARE(shuffled.upcomingCount(), 3);
}

void QueueEngineTest::emptyQueueEndsAndIgnoresEdits()
{
    const QueueEngine empty{};
    QCOMPARE(empty.state().contextIndex, -1);
    const QueueAdvance result = empty.advance(kNext, kManual);
    QVERIFY(result.ended);
    QVERIFY(!result.track);
    QVERIFY(empty.visibleQueue().isEmpty());
    QCOMPARE(empty.removeVisibleEntry(0), empty);
    QCOMPARE(empty.moveVisibleEntry(0, kNext), empty);
    QCOMPARE(empty.removeVisibleEntry(-1), empty);
    QVERIFY(!empty.currentContextTrack());
}

void QueueEngineTest::fromStateDropsAShuffleOrderThatIsNotAPermutation()
{
    QueueState state = QueueEngine::create(numberedTracks(3), 0).state();
    state.shuffle = true;
    state.shuffleOrder = {0, 7, 1};
    const QueueEngine queue = QueueEngine::fromState(state);
    QVERIFY(queue.state().shuffleOrder.isEmpty());
    QCOMPARE(ids(queue.visibleQueue()), QStringList({QStringLiteral("t1"), QStringLiteral("t2")}));
}

void QueueEngineTest::generatorOutsideItsRangeStillShufflesEveryIndex()
{
    for (const double value : {1.0, 5.0, -3.0}) {
        const QList<qsizetype> order = lmp::core::anchoredShuffleOrder(6, 2, constant(value));
        QVERIFY(lmp::core::isPermutation(order, 6));
        QCOMPARE(order.value(0, -1), 2);
    }
}

void QueueEngineTest::snapshotJsonRoundTrip()
{
    QueueSnapshot snapshot;
    snapshot.contextQueue = {localFile(QStringLiteral("D:\\Music\\one.flac")),
                             localFile(QStringLiteral("D:\\Music\\two.flac"))};
    snapshot.contextIndex = 1;
    snapshot.userQueue = {localFile(QStringLiteral("D:\\Music\\three.flac"))};
    snapshot.autoplayIdentities = {QStringLiteral("local|D:\\Music\\two.flac")};
    const QJsonObject json = snapshot.toJson();
    QStringList keys = json.keys();
    keys.sort();
    QCOMPARE(keys,
             QStringList({QStringLiteral("autoplaySongs"), QStringLiteral("contextIndex"),
                          QStringLiteral("contextQueue"), QStringLiteral("userQueue")}));
    QCOMPARE(json.value(QStringLiteral("contextIndex")).toInt(), 1);
    QCOMPARE(json.value(QStringLiteral("contextQueue")).toArray().size(), 2);

    const QueueSnapshot back = QueueSnapshot::fromJson(json);
    QCOMPARE(back.autoplayIdentities, snapshot.autoplayIdentities);
    QCOMPARE(back.contextIndex, 1);
    QCOMPARE(back.contextQueue.size(), 2);
    QCOMPARE(back.contextQueue.at(1).filePath, QStringLiteral("D:\\Music\\two.flac"));
    QCOMPARE(back.userQueue.at(0).filePath, QStringLiteral("D:\\Music\\three.flac"));
    const std::optional<Track> current = QueueEngine::restored(back, Shuffle::Off, RepeatMode::Off).currentContextTrack();
    QVERIFY(current.has_value());
    QCOMPARE(current->filePath, QStringLiteral("D:\\Music\\two.flac"));
}

void QueueEngineTest::malformedSnapshotJsonFallsBack()
{
    QJsonObject json;
    json.insert(QStringLiteral("contextQueue"), QStringLiteral("not a list"));
    json.insert(QStringLiteral("contextIndex"), 1.5);
    json.insert(QStringLiteral("userQueue"),
                QJsonArray({42, localFile(QStringLiteral("D:\\Music\\one.flac")).toSnapshotJson()}));
    const QueueSnapshot snapshot = QueueSnapshot::fromJson(json);
    QVERIFY(snapshot.contextQueue.isEmpty());
    QCOMPARE(snapshot.contextIndex, -1);
    QCOMPARE(snapshot.userQueue.size(), 1);

    QCOMPARE(QueueSnapshot::fromJson(QJsonObject()), QueueSnapshot());
    json.insert(QStringLiteral("contextIndex"), QStringLiteral("2"));
    QCOMPARE(QueueSnapshot::fromJson(json).contextIndex, -1);
    json.insert(QStringLiteral("contextIndex"), 1e12);
    QCOMPARE(QueueSnapshot::fromJson(json).contextIndex, 2147483647);

    // A saved index past the end lands on the last song when restored.
    QueueSnapshot saved;
    saved.contextQueue = numberedTracks(3);
    saved.contextIndex = 2147483647;
    QCOMPARE(QueueEngine::restored(saved, Shuffle::Off, RepeatMode::Off).state().contextIndex, 2);
}

void QueueEngineTest::aRemoteListReplacesOnlyTheSongsItSaw()
{
    // The remote saw b, c and d; e joined later and f is beyond its window.
    const QList<Track> visible{track("b"), track("c"), track("d"), track("e"), track("f")};
    const QSet<QString> seen{lmp::core::queueTrackIdentity(track("b")), lmp::core::queueTrackIdentity(track("c")),
                             lmp::core::queueTrackIdentity(track("d"))};
    // It removed c and moved d first.
    const QList<Track> merged = QueueEngine::mergeRemoteUpcoming(visible, {track("d"), track("b")}, seen);
    QCOMPARE(ids(merged), (QStringList{"d", "b", "e", "f"}));
    // A song it lists that it had not seen is placed where it lists it, once.
    const QList<Track> moved = QueueEngine::mergeRemoteUpcoming(visible, {track("e"), track("b")}, seen);
    QCOMPARE(ids(moved), (QStringList{"e", "b", "f"}));
}

void QueueEngineTest::anEmptyRemoteListClearsEverything()
{
    const QList<Track> visible{track("b"), track("c")};
    QVERIFY(QueueEngine::mergeRemoteUpcoming(visible, {}, {}).isEmpty());
}

void QueueEngineTest::shuffledEditsKeepWhatWasPlayedInPlayOrder()
{
    // Shuffle on: a, b, c, d in the order c, a, b, d; c plays, nothing
    // before it in that order, so nothing was played yet.
    QueueState state;
    state.contextQueue = tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d")});
    state.contextIndex = 2;
    state.shuffle = true;
    state.shuffleOrder = {2, 0, 1, 3};
    QueueEngine core = QueueEngine::fromState(state);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d")}));
    // Removing a takes it out (it was never played, so nothing keeps it).
    const QueueEntry removed = core.visibleQueue().at(0);
    QueueEngine edited = core.removeVisibleEntry(0);
    QCOMPARE(ids(edited.state().contextQueue), QStringList({QStringLiteral("c"), QStringLiteral("b"), QStringLiteral("d")}));
    // ...and Undo can put it back.
    QCOMPARE(ids(edited.restoreVisibleEntry(0, removed).visibleQueue()),
             QStringList({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("d")}));

    // The order b, d, c, a with c playing: b and d were played, a is next.
    state.shuffleOrder = {1, 3, 2, 0};
    core = QueueEngine::fromState(state);
    QCOMPARE(ids(core.visibleQueue()), QStringList({QStringLiteral("a")}));
    edited = core.removeVisibleEntry(0);
    // What was played stays, in the order it played; a is gone.
    QCOMPARE(ids(edited.state().contextQueue), QStringList({QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("c")}));
    QVERIFY(edited.visibleQueue().isEmpty());
    // Clearing what is upcoming keeps the same played songs.
    QCOMPARE(ids(core.commitVisibleOrder({}).state().contextQueue),
             QStringList({QStringLiteral("b"), QStringLiteral("d"), QStringLiteral("c")}));
}

void QueueEngineTest::withoutTracksDropsEverywhereButTheCurrentSong()
{
    const QueueEngine queue = QueueEngine::create(
        tracks({QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("e")}),
        2, tracks({QStringLiteral("x"), QStringLiteral("y")}));
    const QSet<QString> dropped{QStringLiteral("a"), QStringLiteral("c"), QStringLiteral("d"), QStringLiteral("y")};
    const auto drop = [&dropped](const Track& song) { return dropped.contains(song.remoteId); };

    const QueueEngine kept = queue.withoutTracks(drop);
    QCOMPARE(ids(kept.visibleQueue()), QStringList({"x", "e"}));
    QCOMPARE(kept.currentContextTrack()->remoteId, QStringLiteral("c")); // the current song stays
    QCOMPARE(kept.state().contextQueue.size(), 3);                       // b, c, e: the played a went too
    QCOMPARE(kept.state().contextIndex, 1);

    QCOMPARE(queue.withoutTracks([](const Track&) { return false; }), queue);
}

void QueueEngineTest::withoutTracksKeepsTheShuffledPlayOrder()
{
    const QueueEngine queue = QueueEngine::create(numberedTracks(8), 3, {}, Shuffle::On);
    const auto odd = [](const Track& song) { return song.remoteId.back().digitValue() % 2 == 1 && song.remoteId != QStringLiteral("t3"); };

    QStringList expected = ids(queue.visibleQueue());
    expected.removeIf([](const QString& id) { return id.back().digitValue() % 2 == 1; });
    const QueueEngine kept = queue.withoutTracks(odd);
    QCOMPARE(ids(kept.visibleQueue()), expected);
    QVERIFY(kept.state().shuffle);
    QCOMPARE(kept.state().shuffleOrder.size(), kept.state().contextQueue.size());
    QCOMPARE(kept.currentContextTrack()->remoteId, QStringLiteral("t3"));
}

QTEST_GUILESS_MAIN(QueueEngineTest)
#include "tst_queue_engine.moc"
