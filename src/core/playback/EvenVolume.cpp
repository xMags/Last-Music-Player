#include "core/playback/EvenVolume.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/model/Track.h"
#include "core/playback/PlayerController.h"
#include "core/playback/SongLoudnessFinder.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lmp::core {

namespace {

// What music and talk usually come to, for what was not measured.
constexpr double kTypicalSong = -10.0;
constexpr double kTypicalEpisode = -16.0;
// Quieter recordings are mostly noise that nobody wants turned up further.
constexpr double kQuietest = -30.0;
constexpr int kGlideMs = 1500;

} // namespace

EvenVolume::EvenVolume(PlayerController& player, SongLoudnessFinder& finder, std::function<bool()> isOn, QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_finder(finder)
    , m_isOn(std::move(isOn))
{
    m_glide.setDuration(kGlideMs);
    connect(&m_glide, &QVariantAnimation::valueChanged, this,
            [this](const QVariant& gain) { m_player.setSongGain(gain.toDouble()); });

    connect(&m_player, &PlayerController::currentTrackChanged, this, &EvenVolume::moveToGain);
    connect(&m_player, &PlayerController::stateChanged, this, &EvenVolume::measureNext);
    connect(&m_player, &PlayerController::queueChanged, this, &EvenVolume::measureNext);
    connect(&m_finder, &SongLoudnessFinder::finished, this, &EvenVolume::refresh);
}

void EvenVolume::refresh()
{
    moveToGain();
    measureNext();
}

double EvenVolume::gainOf(const Track& track) const
{
    const double typical = addon::isEpisode(track) ? kTypicalEpisode : kTypicalSong;
    const double loudness = std::max(kQuietest, m_finder.loudnessOf(track).value_or(typical));
    return std::pow(10.0, (TargetLoudness - loudness) / 20.0);
}

double EvenVolume::wantedGain() const
{
    const auto& track = m_player.currentTrack();
    return track && m_isOn() ? gainOf(*track) : 1.0;
}

void EvenVolume::moveToGain()
{
    const double gain = wantedGain();
    const bool isGliding = m_glide.state() == QAbstractAnimation::Running;
    if (gain == (isGliding ? m_glide.endValue().toDouble() : m_player.songGain())) {
        return;
    }
    m_glide.stop();
    // While a song loads nothing sounds, so it starts at its own level.
    if (m_player.state() != PlayerController::State::Playing) {
        m_player.setSongGain(gain);
        return;
    }
    m_glide.setStartValue(m_player.songGain());
    m_glide.setEndValue(gain);
    m_glide.start();
}

void EvenVolume::measureNext()
{
    // Only once the song plays, so its own start is not slowed down.
    if (!m_isOn() || m_player.state() != PlayerController::State::Playing) {
        return;
    }
    QList<Track> songs{*m_player.currentTrack()};
    if (const QList<QueueEntry> upcoming = m_player.visibleQueue(); !upcoming.isEmpty()) {
        songs.append(upcoming.first().track);
    }
    m_finder.findFirstOf(songs);
}

} // namespace lmp::core
