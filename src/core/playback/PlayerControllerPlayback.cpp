// The loading half of PlayerController: starting songs, the audio player's
// events, the steps through the queue, broken songs and the history.

#include "core/playback/PlayerController.h"

#include "core/playback/PlaybackSourceRouter.h"
#include "core/playback/QueueTrackIdentity.h"
#include "core/playback/TrackSourceResolver.h"

#include <QFuture>
#include <QLoggingCategory>
#include <QString>

#include <algorithm>
#include <utility>

namespace lmp::core {

namespace {
// What went wrong with a song, never where it comes from (addresses can
// carry tokens).
Q_LOGGING_CATEGORY(lcPlayer, "lmp.playback.player")
} // namespace

void PlayerController::load(const Track& track, double startAtSeconds, bool autoplay, QueueDirection skipDirection,
                            AdvanceTrigger skipTrigger)
{
    if (m_current && !m_endedThisLoad) {
        emit trackLeft(*m_current, m_position, m_duration);
    }
    // A song the external sink cannot take plays here instead.
    if (m_sink != nullptr && !m_sink->accepts(track)) {
        const bool somethingOpen = m_audioLoadId != 0;
        m_audioLoadId = 0;
        forgetStreamDetails();
        if (somethingOpen) {
            m_audio->stop();
        }
        disconnectAudio();
        m_sink = nullptr;
        m_audio = &m_localAudio;
        m_resolver = &m_localResolver;
        connectAudio();
        emit sinkRefused(track);
    }
    m_brokenSkipTimer->stop();
    m_reconnectTimer->stop();
    setStoppedAfterBrokenTracks(false);

    // Silence the previous song while the new one resolves. Its id is
    // forgotten first, so the Idle it reports is ignored.
    const bool somethingOpen = m_audioLoadId != 0;
    m_audioLoadId = 0;
    forgetStreamDetails();
    if (somethingOpen) {
        m_audio->stop();
    }

    const RequestScope::Token token = m_loads.next();
    m_current = track;
    setWantsPlay(autoplay);
    m_startedThisLoad = false;
    m_endedThisLoad = false;
    // Each song gets its own tries at fetching its stream again.
    m_streamRecoveries = 0;
    m_lastStreamRecoveryMs.reset();
    m_skipDirection = skipDirection;
    m_skipTrigger = skipTrigger;
    m_history.begin(track);
    setState(State::Loading);
    emit currentTrackChanged();
    setPosition(startPointOf(track, startAtSeconds));
    setDuration(std::max(0.0, track.durationSeconds));

    // May run at once when the answer is ready; everything above is in
    // place by then. A cancelled resolve counts as a failed one.
    m_resolver->resolve(track)
        .then(this, [this, token](Result<TrackSource> source) { handleResolved(token, source); })
        .onCanceled(this, [this, token]() {
            handleResolved(token, Failure::of(FailureKind::Cancelled, QStringLiteral("The resolve was cancelled.")));
        });
}

void PlayerController::reopenCurrent(bool play)
{
    const RequestScope::Token token = m_loads.next();
    setWantsPlay(play);
    setState(State::Loading);
    m_resolver->resolve(*m_current)
        .then(this, [this, token](Result<TrackSource> source) { handleResolved(token, source); })
        .onCanceled(this, [this, token]() {
            handleResolved(token, Failure::of(FailureKind::Cancelled, QStringLiteral("The resolve was cancelled.")));
        });
}

void PlayerController::handleResolved(RequestScope::Token token, const Result<TrackSource>& source)
{
    if (!m_loads.isCurrent(token)) {
        return; // a newer load started
    }
    if (!source) {
        qCWarning(lcPlayer) << "No source for the song: kind" << static_cast<int>(source.failure().kind) << "status"
                            << source.failure().httpStatus << source.failure().detail;
        if (PlaybackSourceRouter::isRemote(*m_current)) {
            noticeResolveFailure(source.failure());
        } else if (source.failure().kind == FailureKind::NotFound) {
            emit playbackNotice(PlaybackNotice::FileMissing, *m_current, FailureKind::NotFound);
        }
        if (waitsForSource(source.failure())) {
            pauseOnFailedStream();
            return;
        }
        handleTrackFailure(source.failure().kind);
        return;
    }
    forgetStreamDetails();
    openAudio(source.value(), m_position);
}

void PlayerController::openAudio(const TrackSource& source, double startAtSeconds)
{
    m_declaredFormat = source.format;
    m_audioLoadId = playsStation() ? m_audio->openBroadcast(source.url, source.reach, m_wantsPlay)
                                   : m_audio->open(source.url, m_wantsPlay, startAtSeconds);
    // Re-applied for every song, as before, in case the player reset it.
    applyVolume();
}

void PlayerController::advance(QueueDirection direction, AdvanceTrigger trigger, StepReason reason)
{
    const bool automatic = trigger == AdvanceTrigger::Automatic;
    const bool startPaused = reason == StepReason::TrackEnded && m_sleepTimer.stopsAtEnd();
    if (startPaused) {
        m_sleepTimer.cancel();
    }
    const RepeatMode repeatMode = m_queue.state().repeatMode;
    // Repeat-one loops the song that is playing, wherever it came from; a
    // broken song is never looped.
    if (automatic && reason != StepReason::BrokenTrack && repeatMode == RepeatMode::One && m_current) {
        if (startPaused) {
            load(*m_current, 0.0, false, direction, trigger);
        } else {
            replayCurrent();
        }
        return;
    }

    const bool bypassRepeatOne = reason == StepReason::BrokenTrack && repeatMode == RepeatMode::One;
    const QueueEngine from = bypassRepeatOne ? m_queue.withRepeatMode(RepeatMode::Off) : m_queue;
    QueueAdvance result = from.advance(direction, trigger, m_random);
    if (bypassRepeatOne) {
        result.queue = result.queue.withRepeatMode(RepeatMode::One);
    }

    // The only station of a list: starting it again would just cut the sound.
    const bool comesRound = result.track && m_current
                            && queueTrackIdentity(*result.track) == queueTrackIdentity(*m_current);
    if (!automatic && comesRound && playsStation() && m_state != State::Error) {
        return;
    }

    if (direction == QueueDirection::Next && result.track) {
        const QList<Track>& userQueue = m_queue.state().userQueue;
        const bool fromUserQueue =
            !userQueue.isEmpty() && queueTrackIdentity(userQueue.first()) == queueTrackIdentity(*result.track);
        m_backHistory.remember(m_current, m_queue, fromUserQueue ? result.track : std::nullopt);
    }
    applyQueue(result.queue);

    if (result.track) {
        load(*result.track, 0.0, !startPaused, direction, trigger);
        if (!startPaused) {
            emit autoplayExtensionWanted(false);
        }
        return;
    }
    if (!result.ended) {
        return;
    }
    // The queue ran out: the last song stays shown, stopped where it ended.
    m_wantsPlay = false;
    observeHistory(false);
    if (m_audioLoadId != 0 && m_audio->state() == platform::IAudioPlayer::State::Playing) {
        m_audio->pause();
    }
    if (m_state != State::Error) {
        setState(m_current ? State::Paused : State::Idle);
    }
    if (automatic && !startPaused && m_preferences.autoplay() && repeatMode == RepeatMode::Off) {
        emit autoplayExtensionWanted(true);
    }
}

void PlayerController::replayCurrent()
{
    if (m_audioLoadId == 0 || m_state == State::Error) {
        load(*m_current, 0.0, true, m_skipDirection, m_skipTrigger);
        return;
    }
    // Each round is a play of its own in the history.
    m_history.begin(*m_current);
    m_wantsPlay = true;
    m_endedThisLoad = false;
    setPosition(0.0);
    m_audio->play(); // after the end, play starts from the beginning
}

void PlayerController::handleTrackFailure(FailureKind reason)
{
    // A track cued paused by the sleep timer must not start its successor on failure.
    const bool cuedPaused = !m_wantsPlay && !m_startedThisLoad;
    m_wantsPlay = false;
    observeHistory(false);
    setState(State::Error);
    emit trackFailed(*m_current);

    if (cuedPaused || m_queue.visibleQueue().isEmpty()) {
        return;
    }
    if (!m_brokenTracks.skipAfterFailure()) {
        setStoppedAfterBrokenTracks(true);
        if (PlaybackSourceRouter::isRemote(*m_current) || reason == FailureKind::NotFound) {
            emit playbackNotice(PlaybackNotice::RemoteFailuresStopped, *m_current, reason);
        }
        return;
    }
    // Any newer load stops the timer, so when it fires the failed song is
    // still the current one.
    m_brokenSkipTimer->start(BrokenTrackSkipDelay);
}

void PlayerController::skipBrokenTrack()
{
    if (!m_current || m_state != State::Error) {
        return;
    }
    advance(m_skipDirection, m_skipTrigger, StepReason::BrokenTrack);
}

void PlayerController::handleEnded()
{
    m_endedThisLoad = true;
    m_wantsPlay = false;
    observeHistory(false);
    if (m_duration > 0.0) {
        setPosition(m_duration);
    }
    emit trackEnded(*m_current);
    advance(QueueDirection::Next, AdvanceTrigger::Automatic, StepReason::TrackEnded);
}

void PlayerController::onAudioState(quint64 loadId, platform::IAudioPlayer::State state)
{
    if (loadId == 0 || loadId != m_audioLoadId || !m_current) {
        return;
    }
    using AudioState = platform::IAudioPlayer::State;
    switch (state) {
    case AudioState::Loading:
        setState(State::Loading);
        return;
    case AudioState::Paused:
        // The pause after opening means "ready"; with play asked for, the
        // song is still starting.
        if (m_wantsPlay && !m_startedThisLoad) {
            return;
        }
        observeHistory(false);
        setState(State::Paused);
        return;
    case AudioState::Playing:
        if (m_endedThisLoad) {
            // Played again after its end, which is a play of its own.
            m_endedThisLoad = false;
            m_history.begin(*m_current);
        }
        m_startedThisLoad = true;
        m_wantsPlay = true;
        m_brokenTracks.trackStarted();
        // The player opened it without naming its audio.
        if (!m_audioFormat && m_declaredFormat) {
            setAudioFormat(m_declaredFormat);
        }
        setState(State::Playing);
        observeHistory(true);
        return;
    case AudioState::Ended:
        if (playsStation()) {
            recoverStream(); // it dropped out
            return;
        }
        handleEnded();
        return;
    case AudioState::Error:
        // errorOccurred came first and handled it.
        setState(State::Error);
        return;
    case AudioState::Idle:
        observeHistory(false);
        setState(State::Idle);
        return;
    }
}

void PlayerController::onAudioPosition(quint64 loadId, double seconds)
{
    if (loadId == 0 || loadId != m_audioLoadId) {
        return;
    }
    setPosition(std::max(0.0, seconds));
    if (m_state == State::Playing) {
        observeHistory(true);
    }
}

void PlayerController::onAudioStall(quint64 loadId, bool isStalled)
{
    if (loadId == 0 || loadId != m_audioLoadId || m_isStalled == isStalled) {
        return;
    }
    m_isStalled = isStalled;
    emit waitingForSoundChanged();
}

void PlayerController::onAudioFormat(quint64 loadId, const platform::AudioFormat& format)
{
    if (loadId == 0 || loadId != m_audioLoadId) {
        return;
    }
    if (!m_declaredFormat) {
        setAudioFormat(format);
        return;
    }
    // The service read the file itself; the player may only see a general
    // header, which for 24-bit ALAC often says 16.
    platform::AudioFormat merged = *m_declaredFormat;
    const auto fill = [](int& value, int reported) {
        if (value == 0) {
            value = reported;
        }
    };
    fill(merged.bitsPerSample, format.bitsPerSample);
    fill(merged.sampleRateHz, format.sampleRateHz);
    fill(merged.channels, format.channels);
    fill(merged.bitrate, format.bitrate);
    setAudioFormat(merged);
}

void PlayerController::onBroadcastTitle(quint64 loadId, const QString& title)
{
    if (loadId != 0 && loadId == m_audioLoadId) {
        setBroadcastTitle(title);
    }
}

void PlayerController::onAudioDuration(quint64 loadId, double seconds)
{
    if (loadId == 0 || loadId != m_audioLoadId || playsStation()) {
        return;
    }
    setDuration(std::max(0.0, seconds));
}

void PlayerController::onAudioError(quint64 loadId)
{
    if (loadId == 0 || loadId != m_audioLoadId || !m_current || m_state == State::Error) {
        return;
    }
    qCWarning(lcPlayer) << "The audio player could not play the song.";
    // A remote stream can stop working mid-song (its address expired, the
    // connection dropped): it is fetched again rather than skipped. A song
    // that never started is skipped, as one whose address could not be found
    // is; and a song playing from its file on this PC has no stream to fetch
    // again.
    if (m_startedThisLoad && PlaybackSourceRouter::isRemote(*m_current)
        && !PlaybackSourceRouter::playsFromDisk(*m_current)) {
        recoverStream();
        return;
    }
    handleTrackFailure(FailureKind::Unknown);
}

void PlayerController::observeHistory(bool playing)
{
    if (m_history.observe(playing, m_clock.nowMilliseconds(), m_position) && m_current) {
        emit playRecorded(*m_current);
    }
}

} // namespace lmp::core
