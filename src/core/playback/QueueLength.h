#pragma once

#include <QtGlobal>

#include <algorithm>

namespace lmp::core {

// Weeks of music. The whole queue is copied and saved at every song change,
// which a large library played as one list would turn into a pause each time.
inline constexpr qsizetype LongestQueue = 5000;

// How many songs before the chosen one stay within reach of Previous when a
// list is cut.
inline constexpr qsizetype KeptBeforeStart = 500;

// Where the queue made from a list of `total` songs starts in that list, when
// the song at `chosen` is played. It takes LongestQueue songs from there, or
// all of them when there are fewer.
[[nodiscard]] constexpr qsizetype queueStartInList(qsizetype chosen, qsizetype total)
{
    return std::clamp<qsizetype>(chosen - KeptBeforeStart, 0, std::max<qsizetype>(0, total - LongestQueue));
}

} // namespace lmp::core
