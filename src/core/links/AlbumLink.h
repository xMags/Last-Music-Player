#pragma once

#include <QString>

#include <optional>

namespace lmp::core::links {

// The scheme of the links other apps on this PC open the player with.
inline constexpr char LinkScheme[] = "lastmusicplayer";

// The longest link read; anything longer is no link of ours.
inline constexpr qsizetype LongestLink = 1024;

// An album of the account's catalogue, as another app names it:
//
//   lastmusicplayer://open/album/<album id>
//       its page
//   lastmusicplayer://play/album/<album id>?track=<song id>
//       its page, playing from that song, or from the first without one
//
// The ids are the catalogue's own. Anyone can write a link, so it only names
// an album and a song: it carries no address and signs nobody in.
struct AlbumLink {
    QString albumId;
    bool play = false;
    // Only with `play`; empty starts at the first song.
    QString trackId;

    friend bool operator==(const AlbumLink&, const AlbumLink&) = default;
};

// Reads a link; nothing for any other text.
[[nodiscard]] std::optional<AlbumLink> readAlbumLink(const QString& text);

} // namespace lmp::core::links
