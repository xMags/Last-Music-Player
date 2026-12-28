#include "core/addon/AddonSongIdentity.h"

#include <QUrl>

namespace lmp::core::addon {

namespace {

constexpr QLatin1StringView kScheme{"https://"};
// Names under .invalid never exist, so nothing can answer by mistake.
constexpr QLatin1StringView kHostEnd{".addon.invalid/"};
// A song's id is one encoded part of the path, so no song starts like these.
constexpr QLatin1StringView kEpisodeFolder{"episodes/"};
constexpr QLatin1StringView kStationFolder{"stations/"};

[[nodiscard]] QLatin1StringView folderOf(AddonSongKind kind)
{
    switch (kind) {
    case AddonSongKind::Episode:
        return kEpisodeFolder;
    case AddonSongKind::Station:
        return kStationFolder;
    case AddonSongKind::Song:
        break;
    }
    return {};
}

[[nodiscard]] AddonSongKind kindOf(const QString& path)
{
    if (path.startsWith(kEpisodeFolder)) {
        return AddonSongKind::Episode;
    }
    return path.startsWith(kStationFolder) ? AddonSongKind::Station : AddonSongKind::Song;
}

[[nodiscard]] bool isOfKind(const Track& track, AddonSongKind kind)
{
    const std::optional<AddonSongIdentity> identity = addonSongIdentity(track);
    return identity && identity->kind == kind;
}

} // namespace

QString addonSongSourceUrl(const AddonSongIdentity& identity)
{
    const QString id = QString::fromLatin1(QUrl::toPercentEncoding(identity.songId));
    return addonUrl(identity.addonId, folderOf(identity.kind) + id);
}

std::optional<AddonSongIdentity> addonSongIdentity(const Track& track)
{
    const std::optional<AddonUrlParts> parts = addonUrlParts(track.sourceUrl);
    if (!parts) {
        return std::nullopt;
    }
    const AddonSongKind kind = kindOf(parts->path);
    const QString songId = QUrl::fromPercentEncoding(parts->path.sliced(folderOf(kind).size()).toLatin1());
    if (songId.isEmpty()) {
        return std::nullopt;
    }
    return AddonSongIdentity{parts->addonId, songId, kind};
}

bool isAddonSong(const Track& track)
{
    return addonUrlParts(track.sourceUrl).has_value();
}

bool isStation(const Track& track)
{
    return isOfKind(track, AddonSongKind::Station);
}

bool isEpisode(const Track& track)
{
    return isOfKind(track, AddonSongKind::Episode);
}

bool isBroadcast(const Track& track)
{
    return isEpisode(track) || isStation(track);
}

QList<Track> onlySongs(QList<Track> tracks)
{
    tracks.removeIf(&isBroadcast);
    return tracks;
}

QString addonUrl(const QString& addonId, const QString& encodedPath)
{
    return kScheme + addonId + kHostEnd + encodedPath;
}

std::optional<AddonUrlParts> addonUrlParts(const QString& url)
{
    const qsizetype hostEnd = url.indexOf(kHostEnd);
    if (!url.startsWith(kScheme) || hostEnd <= kScheme.size()) {
        return std::nullopt;
    }
    const QString addonId = url.sliced(kScheme.size(), hostEnd - kScheme.size());
    if (addonId.contains(QLatin1Char('/'))) {
        return std::nullopt;
    }
    return AddonUrlParts{addonId, url.sliced(hostEnd + kHostEnd.size())};
}

} // namespace lmp::core::addon
