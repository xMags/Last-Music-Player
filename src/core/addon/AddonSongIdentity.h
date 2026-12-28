#pragma once

#include "core/model/Track.h"

#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <optional>

// Which song of which addon a Track an addon offered is.
namespace lmp::core::addon {

// The `origin` of songs an addon offered itself, and the provider of its
// artists, albums and lists.
inline constexpr QLatin1StringView AddonOrigin{"addon"};

enum class AddonSongKind : quint8 {
    Song,
    // Part of a podcast.
    Episode,
    // Live radio: it has no end and can't be skipped through.
    Station,
};

struct AddonSongIdentity {
    // The addon's id in this app (PlaybackAddon::id).
    QString addonId;
    // The song's id at the addon.
    QString songId;
    AddonSongKind kind = AddonSongKind::Song;

    friend bool operator==(const AddonSongIdentity&, const AddonSongIdentity&) = default;
};

// The sourceUrl of such a song: it names the song wherever songs are kept
// (likes, playlists, plays, the queue) but opens nothing, and carries neither
// the addon's address nor its key.
[[nodiscard]] QString addonSongSourceUrl(const AddonSongIdentity& identity);

// Nothing for any other song.
[[nodiscard]] std::optional<AddonSongIdentity> addonSongIdentity(const Track& track);
[[nodiscard]] bool isAddonSong(const Track& track);
[[nodiscard]] bool isStation(const Track& track);
[[nodiscard]] bool isEpisode(const Track& track);
// Either of the two.
[[nodiscard]] bool isBroadcast(const Track& track);
// The songs among `tracks`: mixes and the listener's taste leave podcasts and
// radio stations out.
[[nodiscard]] QList<Track> onlySongs(QList<Track> tracks);

// The links above are built from an addon and a path below it.
struct AddonUrlParts {
    QString addonId;
    // As it stands in the link, percent-encoded.
    QString path;
};

[[nodiscard]] QString addonUrl(const QString& addonId, const QString& encodedPath);
[[nodiscard]] std::optional<AddonUrlParts> addonUrlParts(const QString& url);

} // namespace lmp::core::addon
