#include "core/playback/PodcastSpeed.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/playback/PlayerController.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"

#include <algorithm>

namespace lmp::core {

namespace {

[[nodiscard]] bool isChoice(double speed)
{
    return std::ranges::any_of(PodcastSpeed::Choices, [speed](double choice) { return choice == speed; });
}

} // namespace

PodcastSpeed::PodcastSpeed(PlayerController& player, SettingsStore& settings, QObject* parent)
    : QObject(parent)
    , m_player(player)
    , m_settings(settings)
{
    if (const double saved = m_settings.number(settings::keys::PodcastSpeed, Normal); isChoice(saved)) {
        m_speed = saved;
    }
    connect(&m_player, &PlayerController::currentTrackChanged, this, &PodcastSpeed::apply);
    apply();
}

void PodcastSpeed::setSpeed(double speed)
{
    if (speed == m_speed || !isChoice(speed)) {
        return;
    }
    m_speed = speed;
    m_settings.setNumber(settings::keys::PodcastSpeed, speed);
    apply();
    emit changed();
}

void PodcastSpeed::apply()
{
    const std::optional<Track>& track = m_player.currentTrack();
    m_player.setRate(track && addon::isEpisode(*track) ? m_speed : Normal);
}

} // namespace lmp::core
