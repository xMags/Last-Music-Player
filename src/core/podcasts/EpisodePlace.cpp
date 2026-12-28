#include "core/podcasts/EpisodePlace.h"

#include <algorithm>

namespace lmp::core::podcasts {

namespace {

[[nodiscard]] double lengthOf(const EpisodePlace& place, double episodeSeconds)
{
    return place.durationSeconds > 0.0 ? place.durationSeconds : episodeSeconds;
}

} // namespace

bool isFinishedAt(double positionSeconds, double durationSeconds)
{
    return durationSeconds > 0.0 && positionSeconds >= durationSeconds - FinishedWithinSeconds;
}

bool isStarted(const EpisodePlace& place)
{
    return !place.isFinished && place.positionSeconds > 0.0;
}

double startSecondsOf(const EpisodePlace& place)
{
    return place.isFinished ? 0.0 : std::max(0.0, place.positionSeconds - ResumeEarlierSeconds);
}

double heardShare(const EpisodePlace& place, double episodeSeconds)
{
    if (place.isFinished) {
        return 1.0;
    }
    const double length = lengthOf(place, episodeSeconds);
    return length > 0.0 ? std::clamp(place.positionSeconds / length, 0.0, 1.0) : 0.0;
}

double secondsLeft(const EpisodePlace& place, double episodeSeconds)
{
    const double length = lengthOf(place, episodeSeconds);
    return isStarted(place) ? std::max(0.0, length - place.positionSeconds) : length;
}

} // namespace lmp::core::podcasts
