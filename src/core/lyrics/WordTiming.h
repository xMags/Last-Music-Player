#pragma once

#include "core/lyrics/LyricsService.h"

#include <QList>
#include <QString>

#include <optional>

namespace lmp::core::lyrics {

// When each word of a synced line is sung, so its light can follow the voice.
// Pure functions; `lines` is always sorted by time.

// A stretch without singing before a line, long enough to show that the song goes on.
struct LyricWait {
    // The line that ends it.
    int line = -1;
    qint64 startMs = 0;
    qint64 endMs = 0;
};

// The words of a line, without times. Scripts written without spaces give one word per
// letter, so that a long line does not count as a single word.
[[nodiscard]] QList<LyricWord> splitWords(const QString& text);

// Spreads the words over `lengthMs` from `startMs`, longer ones getting more of it.
[[nodiscard]] QList<LyricWord> spreadWords(const QString& text, qint64 startMs, qint64 lengthMs);

// The words of a line with the times its source gives, else estimated: sung at an ordinary
// pace from the line's start, and done before the next line begins.
[[nodiscard]] QList<LyricWord> wordTimes(const QList<LyricLine>& lines, int index);

// The waits of a song, in order. An empty line ends the singing before it. Where only the
// lines have times the end of the singing is a guess, so a wait has to be longer to count.
[[nodiscard]] QList<LyricWait> waitsBetween(const QList<LyricLine>& lines);

} // namespace lmp::core::lyrics
