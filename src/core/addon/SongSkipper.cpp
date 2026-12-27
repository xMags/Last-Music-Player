#include "core/addon/SongSkipper.h"

#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"
#include "core/mode/ModeService.h"
#include "core/playback/PlayerController.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lmp::core::addon {

namespace {

// Playback that is no further into a part came to it by playing on.
constexpr qint64 kPlayedIntoMs = 1500;
// The player lands a little beside the place it is sent to.
constexpr qint64 kLandingMs = 250;
// A recording left with less than this has no useful parts.
constexpr qint64 kShortestSongMs = 30000;

[[nodiscard]] qint64 inMilliseconds(double seconds)
{
    return std::isfinite(seconds) ? std::llround(seconds * 1000.0) : 0;
}

} // namespace

SongSkipper::SongSkipper(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    connect(&m_deps.player, &PlayerController::currentTrackChanged, this, &SongSkipper::startSong);
    connect(&m_deps.player, &PlayerController::stateChanged, this, [this]() {
        if (m_deps.player.state() == PlayerController::State::Playing) {
            askOnce();
        }
    });
    connect(&m_deps.player, &PlayerController::positionChanged, this, [this]() { skip(Arrival::ByPlaying); });
}

void SongSkipper::startSong()
{
    ++m_request;
    m_isAsked = false;
    setTimeline({});
    // The player tells of a song before it has set where the song starts.
    QMetaObject::invokeMethod(this, &SongSkipper::askOnce, Qt::QueuedConnection);
}

void SongSkipper::askOnce()
{
    const std::optional<Track>& track = m_deps.player.currentTrack();
    if (m_isAsked || !track || !m_deps.player.playingOrStarting() || !m_deps.isOn()
        || !m_deps.mode.capabilities().skipTalking) {
        return;
    }
    // Known at once for an addon's own song, for others once one was found.
    const std::optional<AddonSongIdentity> song = m_deps.playedAs(*track);
    if (!song || song->kind != AddonSongKind::Song) {
        return;
    }
    m_isAsked = true;
    skipsOf(*track, *song).then(this, [this, request = m_request](const Result<QList<AddonSkip>>& skips) {
        if (request == m_request) {
            takeSkips(skips);
        }
    });
}

QFuture<Result<QList<AddonSkip>>> SongSkipper::skipsOf(const Track& track, const AddonSongIdentity& song)
{
    using Skips = Result<QList<AddonSkip>>;
    if (m_deps.mode.mode() == mode::SourceMode::Account) {
        return m_deps.askServer(track.sourceUrl).then([](const Result<QByteArray>& answer) -> Skips {
            return answer ? Skips(parseSkips(answer.value()).value_or(QList<AddonSkip>())) : Skips(answer.failure());
        });
    }
    const QList<AddonConnection> addons = m_deps.addons.connections(AddonAbility::Skips);
    const auto addon = std::ranges::find(addons, song.addonId, &AddonConnection::addonId);
    return addon != addons.cend() ? m_deps.client.skips(*addon, song.songId)
                                  : QtFuture::makeReadyValueFuture(Skips(QList<AddonSkip>()));
}

void SongSkipper::takeSkips(const Result<QList<AddonSkip>>& skips)
{
    if (!skips) {
        return;
    }
    const SongTimeline timeline(skips.value());
    if (leavesASong(timeline)) {
        setTimeline(timeline);
        skip(Arrival::ByNews);
    }
}

void SongSkipper::setTimeline(const SongTimeline& timeline)
{
    if (timeline == m_timeline) {
        return;
    }
    m_timeline = timeline;
    emit timelineChanged();
}

void SongSkipper::skip(Arrival arrival)
{
    const qint64 now = positionMs();
    const std::optional<AddonSkip> part = m_timeline.skipAt(now);
    if (!part || !m_deps.isOn() || part->endMs - now <= kLandingMs) {
        return;
    }
    if (arrival == Arrival::ByPlaying && now - part->startMs > kPlayedIntoMs) {
        return;
    }
    // A part that lasts to the end still ends the song as usual.
    const qint64 lengthMs = inMilliseconds(m_deps.player.durationSeconds());
    const qint64 target = lengthMs > 0 ? std::min(part->endMs, lengthMs - kLandingMs) : part->endMs;
    if (target > now) {
        m_deps.player.seek(static_cast<double>(target) / 1000.0);
    }
}

qint64 SongSkipper::positionMs() const
{
    return inMilliseconds(m_deps.player.positionSeconds());
}

bool SongSkipper::leavesASong(const SongTimeline& timeline) const
{
    const qint64 lengthMs = inMilliseconds(m_deps.player.durationSeconds());
    return lengthMs <= 0 || lengthMs - timeline.skippedMs() >= kShortestSongMs;
}

} // namespace lmp::core::addon
