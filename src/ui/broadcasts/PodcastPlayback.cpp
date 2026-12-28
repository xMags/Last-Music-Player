#include "ui/broadcasts/PodcastPlayback.h"

#include "core/catalog/ServiceBroadcasts.h"
#include "core/library/TrackActions.h"
#include "core/podcasts/EpisodePlaces.h"

#include <QHash>

#include <algorithm>

namespace lmp::ui {

namespace {

// The row of the episode with this address, or -1.
[[nodiscard]] qsizetype rowOf(const QString& episodeUrl, const QList<core::Track>& episodes)
{
    const auto episode = std::ranges::find(episodes, episodeUrl, &core::Track::sourceUrl);
    return episode == episodes.cend() ? -1 : episode - episodes.cbegin();
}

// The first of them once all were heard, and -1 without any.
[[nodiscard]] qsizetype firstUnheard(const core::podcasts::EpisodePlaces& places, const QList<core::Track>& episodes)
{
    const QHash<QString, core::podcasts::EpisodePlace> placesByUrl = places.byUrl();
    const auto unheard = std::ranges::find_if(episodes, [&placesByUrl](const core::Track& episode) {
        return !placesByUrl.value(episode.sourceUrl).isFinished;
    });
    if (unheard != episodes.cend()) {
        return unheard - episodes.cbegin();
    }
    return episodes.isEmpty() ? -1 : 0;
}

} // namespace

bool isOfPodcast(const core::Track& episode, const QString& podcastUrl)
{
    const auto podcast = core::catalog::podcastOf(episode);
    return podcast && podcast->sourceUrl == podcastUrl;
}

std::optional<core::Track> startedEpisodeOf(const core::podcasts::EpisodePlaces& places, const QString& podcastUrl)
{
    for (const core::Track& episode : places.started()) {
        if (isOfPodcast(episode, podcastUrl)) {
            return episode;
        }
    }
    return std::nullopt;
}

void playPodcast(core::TrackActions& actions, const core::podcasts::EpisodePlaces& places, const QString& podcastUrl,
                 const QList<core::Track>& episodes)
{
    const std::optional<core::Track> started = startedEpisodeOf(places, podcastUrl);
    const qsizetype row = started ? rowOf(started->sourceUrl, episodes) : firstUnheard(places, episodes);
    if (row >= 0) {
        actions.play(episodes.at(row), episodes.sliced(row));
        return;
    }
    // Older than the episodes that were read.
    if (started) {
        actions.play(*started);
    }
}

} // namespace lmp::ui
