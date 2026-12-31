#include <QSignalSpy>
#include <QTest>

#include <memory>

#include "PlayerFixture.h"
#include "core/addon/AddonSongIdentity.h"

using lmp::core::FailureKind;
using lmp::core::PlayerController;
using lmp::core::Track;
using lmp::core::addon::AddonSongKind;
using State = PlayerController::State;

namespace {

Track offered(const QString& title, AddonSongKind kind)
{
    Track track;
    track.title = title;
    track.sourceKind = QStringLiteral("remote");
    track.origin = lmp::core::addon::AddonOrigin;
    track.sourceUrl = lmp::core::addon::addonSongSourceUrl({QStringLiteral("addon-1"), title, kind});
    return track;
}

} // namespace

// Radio stations, which never end, and podcasts, which go on where they were left.
class StationPlaybackTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void aStationHasNoLengthAndNoPlaces();
    void playGoesOnWithWhatIsOnNow();
    void aStationThatDropsOutIsJoinedAgain();
    void aStationThatStaysAwayIsTriedAgainLater();
    void sleepStopsAStationWaitingToReconnect();
    void anotherDeviceStopsAStationWaitingToReconnect();
    void pauseStopsAStationWaitingToReconnect();
    void aPausedStationThatDropsOutStaysPaused();
    void theOnlyStationIsNotStartedAgain();
    void aStationThatIsGoneSaysSo();
    void aStationThatKeepsDroppingOutStops();
    void knowsTheSongWhileTheStationIsOpen();
    void previousLeavesAStation();
    void aPodcastStartsWhereItWasLeft();

private:
    void playStation();

    // Before the player, which uses it.
    std::unique_ptr<PlayerFixture> m_fixture;
    std::unique_ptr<PlayerController> m_player;
};

void StationPlaybackTest::init()
{
    m_player.reset();
    m_fixture = std::make_unique<PlayerFixture>();
    QVERIFY(m_fixture->ok());
    m_player = m_fixture->makeController();
}

void StationPlaybackTest::playStation()
{
    const QList<Track> stations{offered(QStringLiteral("Radio One"), AddonSongKind::Station),
                                offered(QStringLiteral("Radio Two"), AddonSongKind::Station)};
    m_player->playInContext(stations.first(), stations);
    settle();
    m_fixture->audio.start(0.0);
}

void StationPlaybackTest::aStationHasNoLengthAndNoPlaces()
{
    playStation();
    QCOMPARE(m_player->state(), State::Playing);
    QVERIFY(m_fixture->audio.opens.last().isBroadcast);
    // What the system makes up for a stream without an end.
    emit m_fixture->audio.durationChanged(m_fixture->audio.currentLoadId(), 900.0);
    QCOMPARE(m_player->durationSeconds(), 0.0);
    m_fixture->audio.position(100.0);
    m_player->seek(20.0);
    QVERIFY(m_fixture->audio.seeks.isEmpty());
    QCOMPARE(m_player->positionSeconds(), 100.0);
}

void StationPlaybackTest::playGoesOnWithWhatIsOnNow()
{
    playStation();
    m_fixture->audio.position(60.0);
    m_player->togglePlay();
    QCOMPARE(m_fixture->audio.pauseCalls, 1);
    m_fixture->audio.paused();
    QCOMPARE(m_player->state(), State::Paused);

    m_player->togglePlay();
    settle();
    QCOMPARE(m_fixture->audio.playCalls, 0);
    QCOMPARE(m_fixture->audio.opens.size(), 2);
    QCOMPARE(m_fixture->audio.opens.last().startAtSeconds, 0.0);
    QVERIFY(m_fixture->audio.opens.last().autoplay);
}

void StationPlaybackTest::aStationThatDropsOutIsJoinedAgain()
{
    playStation();
    m_fixture->audio.position(100.0);
    m_fixture->audio.end();
    settle();
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("Radio One"));
    QCOMPARE(m_fixture->resolver.refreshCalls, 1);
    QCOMPARE(m_fixture->audio.opens.size(), 2);
    QVERIFY(m_fixture->audio.opens.last().isBroadcast);

    m_fixture->audio.start(0.0);
    m_fixture->audio.fail();
    settle();
    QCOMPARE(m_fixture->audio.opens.size(), 3);
}

void StationPlaybackTest::aStationThatStaysAwayIsTriedAgainLater()
{
    QSignalSpy notices(m_player.get(), &PlayerController::playbackNotice);
    playStation();
    m_fixture->resolver.refreshFailure = FailureKind::Server;
    m_fixture->audio.end();
    settle();
    QCOMPARE(m_player->state(), State::Loading);
    QCOMPARE(notices.count(), 0);

    m_fixture->resolver.refreshFailure.reset();
    m_fixture->clock.advance(static_cast<std::uint64_t>(PlayerController::StationReconnectDelay.count()));
    settle();
    QCOMPARE(m_fixture->audio.opens.size(), 2);
    m_fixture->audio.start(0.0);
    QCOMPARE(m_player->state(), State::Playing);
}

void StationPlaybackTest::sleepStopsAStationWaitingToReconnect()
{
    playStation();
    m_player->sleepTimer().start(15);
    m_fixture->clock.advance(899000);
    m_fixture->resolver.refreshFailure = FailureKind::Server;
    m_fixture->audio.end();
    settle();
    QCOMPARE(m_player->state(), State::Loading);
    m_fixture->resolver.refreshFailure.reset();
    m_fixture->clock.advance(4000);
    settle();
    QCOMPARE(m_player->state(), State::Paused);
    QCOMPARE(m_fixture->audio.opens.size(), 1);
    QVERIFY(!m_player->sleepTimer().active());
    m_player->togglePlay();
    settle();
    QVERIFY(m_fixture->audio.opens.last().autoplay);
    QCOMPARE(m_fixture->audio.opens.size(), 2);
}

void StationPlaybackTest::pauseStopsAStationWaitingToReconnect()
{
    playStation();
    m_fixture->resolver.refreshFailure = FailureKind::Server;
    m_fixture->audio.end();
    settle();
    QCOMPARE(m_player->state(), State::Loading);
    const int tries = m_fixture->resolver.refreshCalls;

    m_player->togglePlay();
    QCOMPARE(m_player->state(), State::Paused);

    m_fixture->clock.advance(static_cast<std::uint64_t>(PlayerController::StationReconnectDelay.count()));
    settle();
    QCOMPARE(m_fixture->resolver.refreshCalls, tries);
}

void StationPlaybackTest::anotherDeviceStopsAStationWaitingToReconnect()
{
    playStation();
    m_fixture->resolver.refreshFailure = FailureKind::Server;
    m_fixture->audio.end();
    settle();
    m_player->pause();
    QCOMPARE(m_player->state(), State::Paused);

    m_fixture->resolver.refreshFailure.reset();
    m_fixture->clock.advance(static_cast<std::uint64_t>(PlayerController::StationReconnectDelay.count()));
    settle();
    QCOMPARE(m_fixture->audio.opens.size(), 1);

    m_player->togglePlay();
    settle();
    QCOMPARE(m_fixture->audio.opens.size(), 2);
    QVERIFY(m_fixture->audio.opens.last().autoplay);
}

void StationPlaybackTest::aPausedStationThatDropsOutStaysPaused()
{
    QSignalSpy notices(m_player.get(), &PlayerController::playbackNotice);
    playStation();
    m_player->togglePlay();
    m_fixture->audio.paused();

    m_fixture->resolver.refreshFailure = FailureKind::Server;
    m_fixture->audio.end();
    settle();
    QCOMPARE(m_player->state(), State::Paused);
    QCOMPARE(m_fixture->resolver.refreshCalls, 0);
    QCOMPARE(notices.count(), 0);

    m_player->togglePlay();
    settle();
    QCOMPARE(m_fixture->audio.opens.size(), 2);
    QVERIFY(m_fixture->audio.opens.last().autoplay);
}

void StationPlaybackTest::theOnlyStationIsNotStartedAgain()
{
    m_player->playTrack(offered(QStringLiteral("Radio One"), AddonSongKind::Station));
    settle();
    m_fixture->audio.start(0.0);
    m_player->next();
    m_player->previous();
    settle();
    QCOMPARE(m_fixture->audio.opens.size(), 1);
    QCOMPARE(m_player->state(), State::Playing);
    QVERIFY(m_player->previousTracks().isEmpty());

    // Of two, either way leads to the other.
    playStation();
    const qsizetype opens = m_fixture->audio.opens.size();
    m_player->next();
    settle();
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("Radio Two"));
    QCOMPARE(m_fixture->audio.opens.size(), opens + 1);
}

void StationPlaybackTest::aStationThatIsGoneSaysSo()
{
    QSignalSpy notices(m_player.get(), &PlayerController::playbackNotice);
    playStation();
    m_fixture->resolver.refreshFailure = FailureKind::Server;
    m_fixture->audio.end();
    settle();
    for (int attempt = 1; attempt < PlayerController::StreamRecoveryAttempts; ++attempt) {
        m_fixture->clock.advance(static_cast<std::uint64_t>(PlayerController::StationReconnectDelay.count()));
        settle();
    }
    QCOMPARE(m_player->state(), State::Paused);
    QCOMPARE(notices.count(), 1);
    QCOMPARE(notices.first().first().value<PlayerController::PlaybackNotice>(),
             PlayerController::PlaybackNotice::StationStopped);
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("Radio One"));

    // Another station stops the tries that are left.
    m_player->next();
    settle();
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("Radio Two"));
}

void StationPlaybackTest::aStationThatKeepsDroppingOutStops()
{
    QSignalSpy notices(m_player.get(), &PlayerController::playbackNotice);
    playStation();
    for (int attempt = 0; attempt < PlayerController::StreamRecoveryAttempts; ++attempt) {
        m_fixture->audio.end();
        settle();
        m_fixture->audio.start(0.0);
    }
    QCOMPARE(notices.count(), 0);
    m_fixture->audio.end();
    settle();
    QCOMPARE(m_player->state(), State::Paused);
    QCOMPARE(notices.count(), 1);
}

void StationPlaybackTest::knowsTheSongWhileTheStationIsOpen()
{
    playStation();
    QSignalSpy changes(m_player.get(), &PlayerController::broadcastTitleChanged);
    const quint64 first = m_fixture->audio.currentLoadId();
    m_fixture->audio.broadcastTitle(QStringLiteral("Asha - One"));
    m_fixture->audio.broadcastTitle(QStringLiteral("Asha - One"));
    QCOMPARE(m_player->broadcastTitle(), QStringLiteral("Asha - One"));
    QCOMPARE(changes.count(), 1);

    // The next station's songs are its own, whatever still comes from the last one.
    m_player->next();
    settle();
    QCOMPARE(m_player->broadcastTitle(), QString());
    m_fixture->audio.broadcastTitleFor(first, QStringLiteral("Asha - Two"));
    QCOMPARE(m_player->broadcastTitle(), QString());
}

void StationPlaybackTest::previousLeavesAStation()
{
    playStation();
    m_player->next();
    settle();
    m_fixture->audio.start(0.0);
    m_fixture->audio.position(100.0);
    m_player->previous();
    settle();
    QCOMPARE(m_player->currentTrack()->title, QStringLiteral("Radio One"));
}

void StationPlaybackTest::aPodcastStartsWhereItWasLeft()
{
    m_player->setStartPoint([](const Track& track) { return lmp::core::addon::isEpisode(track) ? 600.0 : 0.0; });
    m_player->playTrack(offered(QStringLiteral("Talk"), AddonSongKind::Episode));
    settle();
    QCOMPARE(m_fixture->audio.opens.last().startAtSeconds, 600.0);
    m_player->playTrack(offered(QStringLiteral("Song"), AddonSongKind::Song));
    settle();
    QCOMPARE(m_fixture->audio.opens.last().startAtSeconds, 0.0);
}

QTEST_GUILESS_MAIN(StationPlaybackTest)
#include "tst_station_playback.moc"
