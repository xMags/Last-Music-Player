#include "core/addon/AddonContract.h"

#include "core/melometa/MelometaIds.h"
#include "core/melometa/MelometaItems.h"
#include "core/model/Track.h"
#include "core/net/RemoteUrlPolicy.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QUrl>

#include <cmath>

namespace lmp::core::addon {

namespace {

constexpr qsizetype kMaxNameLength = 60;
constexpr qsizetype kMaxSongs = 10;
constexpr qsizetype kMaxSongIdLength = 200;
constexpr QLatin1StringView kSchemeMark{"://"};

[[nodiscard]] QString withScheme(const QString& address)
{
    if (address.contains(kSchemeMark)) {
        return address;
    }
    const QString host = QUrl(QStringLiteral("http://") + address).host();
    const QString scheme = net::isLocalNetworkHost(host) ? QStringLiteral("http://") : QStringLiteral("https://");
    return scheme + address;
}

} // namespace

std::optional<QString> addonAddress(const QString& typed)
{
    QString address = typed.trimmed();
    while (address.endsWith(QLatin1Char('/'))) {
        address.chop(1);
    }
    if (address.isEmpty()) {
        return std::nullopt;
    }
    address = withScheme(address);

    const QUrl url(address, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return std::nullopt;
    }
    if (!url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment()) {
        return std::nullopt;
    }
    const bool secure = url.scheme() == QLatin1StringView("https");
    const bool atHome = url.scheme() == QLatin1StringView("http") && net::isLocalNetworkHost(url.host());
    return secure || atHome ? std::optional(address) : std::nullopt;
}

std::optional<AddonLink> addonLink(const QString& typed)
{
    constexpr QLatin1StringView ending{"/manifest.json"};
    const QString trimmed = typed.trimmed();
    if (!trimmed.endsWith(ending)) {
        return std::nullopt;
    }
    const std::optional<QString> withKey = addonAddress(trimmed.chopped(ending.size()));
    if (!withKey || QUrl(*withKey).path().isEmpty()) {
        return std::nullopt;
    }

    const qsizetype slash = withKey->lastIndexOf(QLatin1Char('/'));
    const std::optional<QString> address = addonAddress(withKey->first(slash));
    if (!address) {
        return std::nullopt;
    }
    return AddonLink{*address, QUrl::fromPercentEncoding(withKey->sliced(slash + 1).toUtf8())};
}

std::optional<AddonManifest> parseManifest(const QByteArray& body)
{
    const QJsonObject root = QJsonDocument::fromJson(body).object();
    if (!root.value(QLatin1StringView("contract")).isDouble()) {
        return std::nullopt;
    }
    const QJsonArray capabilities = root.value(QLatin1StringView("capabilities")).toArray();

    AddonManifest manifest;
    manifest.name = root.value(QLatin1StringView("name")).toString().simplified().left(kMaxNameLength);
    manifest.contract = root.value(QLatin1StringView("contract")).toInt();
    manifest.playsSongs =
        capabilities.contains(QStringLiteral("match")) && capabilities.contains(QStringLiteral("stream"));
    manifest.offersHome = capabilities.contains(QStringLiteral("home"));
    return manifest;
}

QByteArray matchRequest(const Track& track)
{
    QJsonObject song{{QStringLiteral("title"), track.title}};
    if (!track.artist.isEmpty()) {
        song.insert(QStringLiteral("artists"), QJsonArray{track.artist});
    }
    if (!track.album.isEmpty()) {
        song.insert(QStringLiteral("album"), track.album);
    }
    if (track.durationSeconds > 0) {
        song.insert(QStringLiteral("durationMs"), static_cast<qint64>(std::llround(track.durationSeconds * 1000)));
    }
    if (track.sourceTag == melometa::MelometaTag && melometa::isMusicBrainzId(track.catalogId)) {
        song.insert(QStringLiteral("musicBrainzId"), track.catalogId);
    }
    return QJsonDocument(song).toJson(QJsonDocument::Compact);
}

std::optional<QList<AddonSong>> parseSongs(const QByteArray& body)
{
    const QJsonValue candidates = QJsonDocument::fromJson(body).object().value(QLatin1StringView("candidates"));
    if (!candidates.isArray()) {
        return std::nullopt;
    }
    QList<AddonSong> songs;
    for (const QJsonValue& entry : candidates.toArray()) {
        const QJsonObject object = entry.toObject();
        AddonSong song;
        song.id = object.value(QLatin1StringView("id")).toString();
        song.title = object.value(QLatin1StringView("title")).toString();
        song.artist = object.value(QLatin1StringView("artist")).toString();
        song.durationMs = object.value(QLatin1StringView("durationMs")).toInteger();
        if (song.id.isEmpty() || song.id.size() > kMaxSongIdLength || song.title.isEmpty()) {
            continue;
        }
        songs.append(song);
        if (songs.size() == kMaxSongs) {
            break;
        }
    }
    return songs;
}

} // namespace lmp::core::addon
