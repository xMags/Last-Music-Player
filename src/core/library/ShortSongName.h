#pragma once

#include <QString>

namespace lmp::core {

// A song's name for a heading such as "More like ...", where only the name
// matters: "Song – A Tagline | Film (Remix)" becomes "Song". Shorter than
// displayTitle, which keeps what tells one recording from another. The artist
// decides which side of "Artist - Song" is the song.
[[nodiscard]] QString shortSongName(const QString& title, const QString& artist);

} // namespace lmp::core
