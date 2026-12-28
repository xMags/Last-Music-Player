#pragma once

#include <QDateTime>

namespace lmp::core::podcasts {

// Less than this is a look inside, not a start.
inline constexpr double ShortestPlaceSeconds = 15.0;
// This close to the end an episode counts as finished: what is left is mostly credits.
inline constexpr double FinishedWithinSeconds = 45.0;
// Going on starts a little earlier, to find the way back into the sentence.
inline constexpr double ResumeEarlierSeconds = 3.0;

// Where the listener stopped in an episode.
struct EpisodePlace {
    double positionSeconds = 0.0;
    // 0 while it is not known.
    double durationSeconds = 0.0;
    bool isFinished = false;
    // When the listener was there.
    QDateTime updatedAt;

    friend bool operator==(const EpisodePlace&, const EpisodePlace&) = default;
};

[[nodiscard]] bool isFinishedAt(double positionSeconds, double durationSeconds);
// In the middle of it.
[[nodiscard]] bool isStarted(const EpisodePlace& place);
// A finished episode starts over, any other where it was left.
[[nodiscard]] double startSecondsOf(const EpisodePlace& place);
// How much was heard, from 0 to 1. `episodeSeconds` counts where the place knows no length.
[[nodiscard]] double heardShare(const EpisodePlace& place, double episodeSeconds);
// How much is left of a started episode, all of any other; 0 when no length is known.
[[nodiscard]] double secondsLeft(const EpisodePlace& place, double episodeSeconds);

} // namespace lmp::core::podcasts
