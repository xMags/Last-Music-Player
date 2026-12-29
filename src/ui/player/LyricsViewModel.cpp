#include "ui/player/LyricsViewModel.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/model/DisplayTitle.h"
#include "core/playback/PlayerController.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace lmp::ui {

namespace lyrics = core::lyrics;

namespace {

[[nodiscard]] qint64 playingLengthMs(const core::PlayerController& player)
{
    const double seconds = player.durationSeconds();
    return std::isfinite(seconds) && seconds > 0 ? std::llround(seconds * 1000.0) : 0;
}

} // namespace

LyricsViewModel::LyricsViewModel(core::PlayerController& player, lyrics::LyricsService& service, SavedLyrics saved,
                                 FetchesOnline fetchesOnline, QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_lyrics(service)
    , m_saved(std::move(saved))
    , m_fetchesOnline(std::move(fetchesOnline))
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(DebounceMs);
    connect(&m_debounce, &QTimer::timeout, this, &LyricsViewModel::load);
    m_nextChange.setSingleShot(true);
    m_nextChange.setTimerType(Qt::PreciseTimer);
    connect(&m_nextChange, &QTimer::timeout, this, &LyricsViewModel::lightLine);
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &LyricsViewModel::onTrackChanged);
    connect(&m_player, &core::PlayerController::positionChanged, this, &LyricsViewModel::followPosition);
    connect(&m_player, &core::PlayerController::stateChanged, this, &LyricsViewModel::followPosition);
    connect(&m_player, &core::PlayerController::waitingForSoundChanged, this, &LyricsViewModel::followPosition);
    connect(&m_player, &core::PlayerController::durationChanged, this, &LyricsViewModel::onDurationChanged);
    onTrackChanged();
}

QStringList LyricsViewModel::lines() const
{
    QStringList list;
    list.reserve(m_result.synced.size());
    for (const lyrics::LyricLine& line : m_result.synced) {
        list.append(line.text);
    }
    return list;
}

void LyricsViewModel::onTrackChanged()
{
    const std::optional<core::Track>& track = m_player.currentTrack();
    // Nobody writes lyrics for a radio station or a podcast episode.
    if (!track || core::addon::isBroadcast(*track)) {
        ++m_request;
        m_debounce.stop();
        m_songKey.clear();
        m_songTitle.clear();
        m_result = {};
        setState(QStringLiteral("idle"));
        return;
    }
    const QString key = lyrics::LyricsService::songKey(*track);
    // The same song again (a new play of it, a queue change): keep what shows.
    if (key == m_songKey && m_state != QLatin1StringView("idle") && m_state != QLatin1StringView("unavailable")) {
        return;
    }
    ++m_request;
    m_askedLengthMs = 0;
    m_songKey = key;
    m_songTitle = core::displayTitle(track->title);
    m_result = {};
    if (!m_lyrics.available() && !m_saved) {
        showNothingToAsk();
        return;
    }
    if (key == m_failedKey) {
        setState(QStringLiteral("failed"));
        return;
    }
    setState(QStringLiteral("loading"));
    m_debounce.start();
}

void LyricsViewModel::load()
{
    const std::optional<core::Track>& track = m_player.currentTrack();
    if (!track || lyrics::LyricsService::songKey(*track) != m_songKey) {
        return;
    }
    const std::uint64_t request = ++m_request;
    const QString key = m_songKey;
    if (!m_saved) {
        loadOnline(*track, request, key);
        return;
    }
    const core::Track song = *track;
    m_saved(song).then(this, [this, request, key, song](const std::optional<lyrics::LyricsResult>& saved) {
        if (request != m_request || key != m_songKey) {
            return;
        }
        if (saved && saved->found) {
            show(*saved);
            return;
        }
        loadOnline(song, request, key);
    });
}

void LyricsViewModel::loadOnline(const core::Track& track, std::uint64_t request, const QString& key)
{
    if (!m_lyrics.available()) {
        showNothingToAsk();
        return;
    }
    m_lyrics.lyricsFor(track).then(this, [this, request, key](const core::Result<lyrics::LyricsResult>& answer) {
        if (request != m_request || key != m_songKey) {
            return;
        }
        if (!answer) {
            m_failedKey = key;
            setState(QStringLiteral("failed"));
            return;
        }
        if (m_failedKey == key) {
            m_failedKey.clear();
        }
        show(answer.value());
    });
}

void LyricsViewModel::show(const lyrics::LyricsResult& result)
{
    m_result = result;
    m_waits = lyrics::waitsBetween(result.synced);
    m_activeLine = -1;
    m_waitingLine = -1;
    if (result.found && !result.synced.isEmpty()) {
        showTimedLyrics();
        return;
    }
    if (result.found && !result.plain.trimmed().isEmpty()) {
        setState(QStringLiteral("plain"));
        return;
    }
    setState(result.instrumental ? QStringLiteral("instrumental") : QStringLiteral("missing"));
}

void LyricsViewModel::showTimedLyrics()
{
    const bool fits = timesFit();
    setState(fits ? QStringLiteral("synced") : QStringLiteral("plain"));
    followPosition();

    const qint64 lengthMs = songLengthMs();
    if (!fits && lengthMs != m_askedLengthMs) {
        askForLength(lengthMs);
    }
}

void LyricsViewModel::onDurationChanged()
{
    const std::optional<core::Track>& track = m_player.currentTrack();
    if (m_result.synced.isEmpty() || !track || lyrics::LyricsService::songKey(*track) != m_songKey) {
        return;
    }
    const bool followsAlready = m_state == QLatin1StringView("synced") && timesFit();
    if (!followsAlready) {
        showTimedLyrics();
    }
}

bool LyricsViewModel::timesFit() const
{
    return countsSongTime() || lyrics::lengthsAgree(m_result.durationMs, playingLengthMs(m_player));
}

bool LyricsViewModel::countsSongTime() const
{
    return !m_timeline.isWhole() && lyrics::lengthsAgree(m_result.durationMs, songLengthMs());
}

qint64 LyricsViewModel::songLengthMs() const
{
    return std::max<qint64>(0, playingLengthMs(m_player) - m_timeline.skippedMs());
}

void LyricsViewModel::setTimeline(const core::addon::SongTimeline& timeline)
{
    m_timeline = timeline;
    if (!m_result.synced.isEmpty()) {
        showTimedLyrics();
    }
}

void LyricsViewModel::askForLength(qint64 lengthMs)
{
    m_askedLengthMs = lengthMs;
    core::Track song = *m_player.currentTrack();
    song.durationSeconds = static_cast<double>(lengthMs) / 1000.0;
    const std::uint64_t request = ++m_request;
    m_lyrics.lyricsFor(song).then(this, [this, request](const core::Result<lyrics::LyricsResult>& answer) {
        // Without a better answer the words stay as they are.
        if (request == m_request && answer && answer.value().found) {
            show(answer.value());
        }
    });
}

void LyricsViewModel::showNothingToAsk()
{
    const bool asksOnline = !m_fetchesOnline || m_fetchesOnline();
    setState(asksOnline ? QStringLiteral("unavailable") : QStringLiteral("missing"));
}

void LyricsViewModel::followPosition()
{
    if (m_state != QLatin1StringView("synced")) {
        return;
    }
    markPosition();
    lightLine();
    emit positionReported();
}

void LyricsViewModel::markPosition()
{
    const double seconds = m_player.positionSeconds();
    const qint64 playedMs = std::isfinite(seconds) ? std::llround(seconds * 1000.0) : 0;
    const bool isMoving = m_player.state() == core::PlayerController::State::Playing && !m_player.waitingForSound();
    m_position.report(playedMs, isMoving);
}

qint64 LyricsViewModel::songTimeMs() const
{
    const qint64 playedMs = m_position.now();
    return countsSongTime() ? m_timeline.songTime(playedMs) : playedMs;
}

QList<lyrics::LyricWord> LyricsViewModel::wordsOf(int line) const
{
    return lyrics::wordTimes(m_result.synced, line);
}

void LyricsViewModel::lightLine()
{
    if (m_state != QLatin1StringView("synced")) {
        return;
    }
    const qint64 songMs = songTimeMs() + LeadMs;
    const int active = lyrics::activeLineIndex(m_result.synced, songMs);
    const lyrics::LyricWait* wait = waitAt(songMs);
    const int waiting = wait ? wait->line : -1;
    if (active != m_activeLine || waiting != m_waitingLine) {
        m_activeLine = active;
        m_waitingLine = waiting;
        emit activeLineChanged();
    }
    wakeAtNextChange(songMs);
}

const lyrics::LyricWait* LyricsViewModel::waitAt(qint64 songMs) const
{
    const auto wait = std::find_if(m_waits.cbegin(), m_waits.cend(), [songMs](const lyrics::LyricWait& each) {
        return songMs >= each.startMs && songMs < each.endMs;
    });
    return wait == m_waits.cend() ? nullptr : &*wait;
}

void LyricsViewModel::wakeAtNextChange(qint64 songMs)
{
    m_nextChange.stop();
    if (!m_position.isMoving()) {
        return;
    }
    qint64 nextMs = std::numeric_limits<qint64>::max();
    if (m_activeLine + 1 < m_result.synced.size()) {
        nextMs = m_result.synced.at(m_activeLine + 1).timeMs;
    }
    for (const lyrics::LyricWait& wait : std::as_const(m_waits)) {
        if (wait.startMs > songMs) {
            nextMs = std::min(nextMs, wait.startMs);
            break;
        }
    }
    // Anything later than the next report is seen to then.
    if (nextMs - songMs < SmoothPosition::LongestGapMs) {
        m_nextChange.start(static_cast<int>(std::max<qint64>(1, nextMs - songMs)));
    }
}

qreal LyricsViewModel::waitShare() const
{
    const qint64 songMs = songTimeMs();
    const auto wait = std::find_if(m_waits.cbegin(), m_waits.cend(),
                                   [this](const lyrics::LyricWait& each) { return each.line == m_waitingLine; });
    if (wait == m_waits.cend()) {
        return 1.0;
    }
    const auto lengthMs = static_cast<qreal>(wait->endMs - wait->startMs);
    return std::clamp(static_cast<qreal>(songMs - wait->startMs) / lengthMs, 0.0, 1.0);
}

int LyricsViewModel::waitLeftMs() const
{
    if (m_waitingLine < 0 || m_waitingLine >= m_result.synced.size()) {
        return 0;
    }
    return static_cast<int>(std::max<qint64>(0, m_result.synced.at(m_waitingLine).timeMs - songTimeMs()));
}

void LyricsViewModel::seekToLine(int index)
{
    if (m_state != QLatin1StringView("synced") || index < 0 || index >= m_result.synced.size()) {
        return;
    }
    const qint64 lineMs = m_result.synced.at(index).timeMs;
    m_player.seek(static_cast<double>(countsSongTime() ? m_timeline.recordingTime(lineMs) : lineMs) / 1000.0);
}

void LyricsViewModel::retry()
{
    if (!m_player.currentTrack() || (!m_lyrics.available() && !m_saved)) {
        return;
    }
    m_failedKey.clear();
    m_askedLengthMs = 0;
    ++m_request;
    m_result = {};
    setState(QStringLiteral("loading"));
    m_debounce.stop();
    load();
}

void LyricsViewModel::reload()
{
    m_songKey.clear();
    m_failedKey.clear();
    onTrackChanged();
}

void LyricsViewModel::setState(const QString& state)
{
    m_state = state;
    if (state != QLatin1StringView("synced")) {
        m_nextChange.stop();
    }
    if (state != QLatin1StringView("synced") && (m_activeLine != -1 || m_waitingLine != -1)) {
        m_activeLine = -1;
        m_waitingLine = -1;
        emit activeLineChanged();
    }
    emit changed();
}

} // namespace lmp::ui
