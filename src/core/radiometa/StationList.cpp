#include "core/radiometa/StationList.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/ContentLanguages.h"
#include "core/net/Json.h"
#include "core/radiometa/StationName.h"
#include "core/radiometa/StationRanking.h"
#include "core/stations/StationSound.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QUrl>

#include <utility>

namespace lmp::core::radiometa {

namespace {

constexpr qsizetype MaxTextLength = 200;
constexpr qsizetype MaxTags = 12;
constexpr qsizetype MaxLanguages = 3;
// Playback addons put this before the directory's id.
constexpr QLatin1StringView AddonStationPrefix{"st-"};

[[nodiscard]] QString textOf(const QJsonObject& object, QLatin1StringView key)
{
    return object.value(key).toString().simplified();
}

[[nodiscard]] StationEntry entryOf(const QJsonObject& object)
{
    return {.id = textOf(object, QLatin1StringView("stationuuid")),
            .name = textOf(object, QLatin1StringView("name")).left(MaxTextLength),
            .address = textOf(object, QLatin1StringView("url_resolved")),
            .codec = textOf(object, QLatin1StringView("codec")),
            .pictureUrl = textOf(object, QLatin1StringView("favicon")),
            .countryCode = textOf(object, QLatin1StringView("countrycode")),
            .languages = textOf(object, QLatin1StringView("language")),
            .tags = textOf(object, QLatin1StringView("tags")),
            .isInPieces = object.value(QLatin1StringView("hls")).toInt() != 0,
            .clicks = object.value(QLatin1StringView("clickcount")).toInt()};
}

[[nodiscard]] bool isStationId(const QString& id)
{
    static const QRegularExpression uuid(QStringLiteral(R"(\A[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}\z)"));
    return uuid.match(id).hasMatch();
}

[[nodiscard]] bool isPlayable(const StationEntry& entry)
{
    static const QSet<QString> playable{QStringLiteral("MP3"), QStringLiteral("AAC"), QStringLiteral("AAC+")};
    // The directory often can't tell for a station that is sent in pieces.
    static const QString unknown = QStringLiteral("UNKNOWN");
    const QString sound = entry.codec.section(u',', 0, 0);
    return entry.isInPieces ? playable.contains(sound) || sound == unknown : playable.contains(entry.codec);
}

[[nodiscard]] QStringList firstOf(const QString& list, qsizetype limit)
{
    QStringList words;
    for (const QString& part : list.split(u',')) {
        const QString word = part.trimmed();
        if (!word.isEmpty() && words.size() < limit) {
            words.append(word);
        }
    }
    return words;
}

[[nodiscard]] QString pictureOf(const StationEntry& entry)
{
    const QUrl address(entry.pictureUrl, QUrl::StrictMode);
    return address.isValid() && address.scheme() == QLatin1StringView("https") ? entry.pictureUrl : QString();
}

// The line under the name: what it plays, else where it is from.
[[nodiscard]] QString aboutOf(const StationEntry& entry, const QString& name)
{
    const QString line = stations::stationLine(firstOf(entry.languages, MaxLanguages), firstOf(entry.tags, MaxTags));
    const QString about = line.isEmpty() ? catalog::regionDisplayName(entry.countryCode) : line;
    return about.isEmpty() ? name : about;
}

[[nodiscard]] Track trackOf(const StationEntry& entry)
{
    Track track;
    track.title = tidyStationName(entry.name);
    track.artist = aboutOf(entry, track.title);
    track.artworkUrl = pictureOf(entry);
    track.sourceKind = QStringLiteral("remote");
    track.origin = addon::AddonOrigin;
    track.sourceUrl = addon::addonSongSourceUrl(
        {.addonId = RadiometaId, .songId = entry.id, .kind = addon::AddonSongKind::Station});
    return track;
}

} // namespace

Result<QList<Track>> stationsIn(const QByteArray& answer, qsizetype limit)
{
    const Result<QJsonArray> parsed = json::parseArray(answer);
    if (!parsed) {
        return parsed.failure();
    }
    QList<StationEntry> entries;
    entries.reserve(parsed.value().size());
    for (const QJsonValue& value : parsed.value()) {
        const StationEntry entry = entryOf(value.toObject());
        if (!entry.name.isEmpty() && isStationId(entry.id) && isPlayable(entry)) {
            entries.append(entry);
        }
    }

    QList<Track> stations;
    QSet<QString> seen;
    for (const StationEntry& entry : ranked(std::move(entries))) {
        const QString key = stationKey(entry.name);
        if (seen.contains(key) || seen.contains(entry.address)) {
            continue;
        }
        seen << key << entry.address;
        stations.append(trackOf(entry));
        if (stations.size() == limit) {
            break;
        }
    }
    return stations;
}

bool isRadiometaStation(const Track& track)
{
    const std::optional<addon::AddonSongIdentity> identity = addon::addonSongIdentity(track);
    return identity && identity->addonId == RadiometaId && directoryStationId(track);
}

std::optional<QString> directoryStationId(const Track& track)
{
    const std::optional<addon::AddonSongIdentity> identity = addon::addonSongIdentity(track);
    if (!identity || identity->kind != addon::AddonSongKind::Station) {
        return std::nullopt;
    }
    const bool isOurs = identity->addonId == RadiometaId;
    if (!isOurs && !identity->songId.startsWith(AddonStationPrefix)) {
        return std::nullopt;
    }
    const QString id = isOurs ? identity->songId : identity->songId.sliced(AddonStationPrefix.size());
    return isStationId(id) ? std::optional(id) : std::nullopt;
}

Track asAccountStation(Track station)
{
    if (const std::optional<QString> id = directoryStationId(station)) {
        station.remoteId = RadiometaId + QLatin1Char('-') + *id;
    }
    return station;
}

} // namespace lmp::core::radiometa
