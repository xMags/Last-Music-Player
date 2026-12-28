#pragma once

#include "core/model/Track.h"

#include <QList>
#include <QString>

#include <optional>

namespace lmp::core {
class TrackActions;
namespace podcasts {
class EpisodePlaces;
} // namespace podcasts
} // namespace lmp::core

namespace lmp::ui {

// What a podcast's page and the menu of its card both do. `podcastUrl` is the
// address the podcast goes by.

[[nodiscard]] bool isOfPodcast(const core::Track& episode, const QString& podcastUrl);

// The episode of the podcast that the listener is in the middle of.
[[nodiscard]] std::optional<core::Track> startedEpisodeOf(const core::podcasts::EpisodePlaces& places,
                                                          const QString& podcastUrl);

// Goes on with that episode, or begins with the first of `episodes` that was not
// heard. Those after it follow.
void playPodcast(core::TrackActions& actions, const core::podcasts::EpisodePlaces& places, const QString& podcastUrl,
                 const QList<core::Track>& episodes);

} // namespace lmp::ui
