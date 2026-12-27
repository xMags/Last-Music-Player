#include "core/remote/TrackJson.h"

#include "core/account/AccountMusicContract.h"
#include "core/net/ArtworkUrl.h"
#include "core/net/RemoteUrlPolicy.h"
#include "core/text/CaseFold.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>

#include <optional>

namespace lmp::core::remote::track_json {

namespace {

bool isRemoteKind(const Track& track)
{
    return foldCaseAscii(track.sourceKind) == QLatin1StringView("remote");
}

std::optional<account::PortableAccountTrack> portableTrack(const Track& track)
{
    if (!isCompatibleAccountRemoteTrack(track)) {
        return std::nullopt;
    }
    account::PortableAccountTrack value;
    value.id = track.remoteId;
    value.title = track.title;
    value.artist = track.artist;
    value.album = track.album;
    value.genre = track.genre;
    value.artworkUrl = net::durableAccountArtworkUrl(track.artworkUrl);
    value.sourceKind = track.sourceKind;
    if (!track.sourceTag.isEmpty()) {
        value.provider = track.sourceTag;
    } else if (track.origin != QLatin1StringView("account")) {
        value.provider = track.origin;
    }
    value.sourceUrl = track.sourceUrl;
    value.catalogId = track.catalogId;
    value.albumCatalogId = track.albumCatalogId;
    value.artistCatalogId = track.artistCatalogId;
    value.durationSec = track.durationSeconds;
    if (!account::isValidPortableTrack(value)) {
        return std::nullopt;
    }
    return value;
}

} // namespace

bool isCompatibleAccountRemoteTrack(const Track& track, bool requireRemoteId)
{
    if (!isRemoteKind(track) || (requireRemoteId && track.remoteId.isEmpty())) {
        return false;
    }
    return net::isSafeRemoteUrl(track.sourceUrl, net::RemoteUrlUse::Durable);
}

QByteArray accountTrackJson(const Track& track)
{
    const std::optional<account::PortableAccountTrack> value = portableTrack(track);
    return value ? account::serializePortableTrack(*value) : QByteArray();
}

QByteArray accountPlaylistJson(const QString& name)
{
    const QString title = name.trimmed();
    if (title.isEmpty()) {
        return {};
    }
    QJsonObject object;
    object.insert(QLatin1StringView("name"), title);
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QByteArray accountPlaylistImportJson(const QString& sourceUrl)
{
    const QString canonical = sourceUrl.trimmed();
    if (!net::isHttpUrl(canonical)) {
        return {};
    }
    QJsonObject object;
    object.insert(QLatin1StringView("sourceUrl"), canonical);
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QByteArray accountPlaylistUpdateJson(const QString& name, const QList<Track>& tracks)
{
    QList<account::PortableAccountTrack> portableTracks;
    portableTracks.reserve(tracks.size());
    for (const Track& track : tracks) {
        if (std::optional<account::PortableAccountTrack> value = portableTrack(track)) {
            portableTracks.append(std::move(*value));
        }
    }
    return account::serializePlaylistReplacement(name.trimmed(), portableTracks);
}

} // namespace lmp::core::remote::track_json
