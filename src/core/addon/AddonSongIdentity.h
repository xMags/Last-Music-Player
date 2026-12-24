#pragma once

#include "core/model/Track.h"

#include <QLatin1StringView>
#include <QString>

#include <optional>

// Which song of which addon a Track from an addon's Home row is.
namespace lmp::core::addon {

// The `origin` of songs an addon offered itself.
inline constexpr QLatin1StringView AddonOrigin{"addon"};

struct AddonSongIdentity {
    // The addon's id in this app (PlaybackAddon::id).
    QString addonId;
    // The song's id at the addon.
    QString songId;

    friend bool operator==(const AddonSongIdentity&, const AddonSongIdentity&) = default;
};

// The sourceUrl of such a song: it names the song wherever songs are kept
// (likes, playlists, plays, the queue) but opens nothing, and carries neither
// the addon's address nor its key.
[[nodiscard]] QString addonSongSourceUrl(const AddonSongIdentity& identity);

// Nothing for any other song.
[[nodiscard]] std::optional<AddonSongIdentity> addonSongIdentity(const Track& track);
[[nodiscard]] bool isAddonSong(const Track& track);

} // namespace lmp::core::addon
