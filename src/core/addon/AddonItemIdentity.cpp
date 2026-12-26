#include "core/addon/AddonItemIdentity.h"

#include "core/addon/AddonSongIdentity.h"

#include <QLatin1StringView>
#include <QUrl>

#include <array>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr std::array<std::pair<AddonItemKind, QLatin1StringView>, 4> kFolders{{
    {AddonItemKind::Artist, QLatin1StringView("artists")},
    {AddonItemKind::Album, QLatin1StringView("albums")},
    {AddonItemKind::Playlist, QLatin1StringView("playlists")},
    {AddonItemKind::Podcast, QLatin1StringView("podcasts")},
}};

[[nodiscard]] QLatin1StringView folderOf(AddonItemKind kind)
{
    for (const auto& [known, folder] : kFolders) {
        if (known == kind) {
            return folder;
        }
    }
    return {};
}

[[nodiscard]] QString firstArtistOf(const Track& song)
{
    const QString named = song.primaryArtistName.trimmed();
    return named.isEmpty() ? song.artist.section(QStringLiteral(", "), 0, 0).trimmed() : named;
}

} // namespace

account::LibraryArtistIdentity addonPageIdentity(const AddonItemIdentity& item, const QString& name)
{
    const QString path =
        folderOf(item.kind) + QLatin1Char('/') + QString::fromLatin1(QUrl::toPercentEncoding(item.itemId));
    return {item.itemId, addonUrl(item.addonId, path), name, AddonOrigin};
}

std::optional<AddonItemIdentity> addonItemIdentity(const account::LibraryArtistIdentity& identity)
{
    return identity.provider == AddonOrigin ? addonItemOfUrl(identity.sourceUrl) : std::nullopt;
}

std::optional<AddonItemIdentity> addonItemOfUrl(const QString& sourceUrl)
{
    const std::optional<AddonUrlParts> parts = addonUrlParts(sourceUrl);
    if (!parts) {
        return std::nullopt;
    }
    for (const auto& [kind, folder] : kFolders) {
        if (parts->path.startsWith(folder + QLatin1Char('/'))) {
            const QString id = QUrl::fromPercentEncoding(parts->path.sliced(folder.size() + 1).toLatin1());
            return AddonItemIdentity{parts->addonId, kind, id};
        }
    }
    return std::nullopt;
}

std::optional<account::LibraryArtistIdentity> addonArtistOf(const Track& song)
{
    const std::optional<AddonSongIdentity> identity = addonSongIdentity(song);
    const QString name = firstArtistOf(song);
    if (!identity || identity->kind != AddonSongKind::Song || name.isEmpty()) {
        return std::nullopt;
    }
    return addonPageIdentity({identity->addonId, AddonItemKind::Artist, song.artistCatalogId}, name);
}

std::optional<account::LibraryArtistIdentity> addonAlbumOf(const Track& song)
{
    const std::optional<AddonSongIdentity> identity = addonSongIdentity(song);
    if (!identity || song.albumCatalogId.isEmpty()) {
        return std::nullopt;
    }
    const AddonItemKind kind =
        identity->kind == AddonSongKind::Episode ? AddonItemKind::Podcast : AddonItemKind::Album;
    return addonPageIdentity({identity->addonId, kind, song.albumCatalogId}, song.album);
}

} // namespace lmp::core::addon
