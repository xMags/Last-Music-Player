#include "core/addon/AddonSongIdentity.h"

#include <QUrl>

namespace lmp::core::addon {

namespace {

constexpr QLatin1StringView kScheme{"https://"};
// Names under .invalid never exist, so nothing can answer by mistake.
constexpr QLatin1StringView kHostEnd{".addon.invalid/"};

} // namespace

QString addonSongSourceUrl(const AddonSongIdentity& identity)
{
    return kScheme + identity.addonId + kHostEnd + QString::fromLatin1(QUrl::toPercentEncoding(identity.songId));
}

std::optional<AddonSongIdentity> addonSongIdentity(const Track& track)
{
    const qsizetype hostEnd = track.sourceUrl.indexOf(kHostEnd);
    if (track.origin != AddonOrigin || !track.sourceUrl.startsWith(kScheme) || hostEnd < 0) {
        return std::nullopt;
    }
    const QString addonId = track.sourceUrl.mid(kScheme.size(), hostEnd - kScheme.size());
    const QString songId = QUrl::fromPercentEncoding(track.sourceUrl.mid(hostEnd + kHostEnd.size()).toLatin1());
    if (addonId.isEmpty() || songId.isEmpty()) {
        return std::nullopt;
    }
    return AddonSongIdentity{addonId, songId};
}

bool isAddonSong(const Track& track)
{
    return track.origin == AddonOrigin;
}

} // namespace lmp::core::addon
