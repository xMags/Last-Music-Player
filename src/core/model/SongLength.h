#pragma once

#include <QString>

namespace lmp::core {

struct Track;

// A song's length as every list and player shows it, "3:41" or "1:02:05": from the
// seconds when they are known, otherwise the text stored with the song.
// Empty while the length is not known, never "0:00".
[[nodiscard]] QString songLengthText(const Track& track);

// The same for a plain number of seconds; empty for 0, less, or no number.
[[nodiscard]] QString songLengthText(double seconds);

// A place in a song, "0:00" at its start.
[[nodiscard]] QString clockText(double seconds);

} // namespace lmp::core
