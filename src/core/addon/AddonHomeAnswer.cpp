#include "core/addon/AddonHomeAnswer.h"

#include "core/addon/AddonContract.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/model/SongLength.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QSet>
#include <QStringList>

#include <chrono>

namespace lmp::core::addon {

namespace {

constexpr qsizetype kMaxIdLength = 200;
constexpr qsizetype kMaxRowTitleLength = 80;
constexpr qsizetype kMaxTextLength = 300;
constexpr qsizetype kMaxArtists = 10;
constexpr std::chrono::milliseconds kLongestSong{std::chrono::hours(24)};

[[nodiscard]] QString textOf(const QJsonValue& value, qsizetype maxLength)
{
    return value.toString().simplified().left(maxLength).trimmed();
}

// Ids are sent back as they came, so a long one is refused, not cut.
[[nodiscard]] QString idOf(const QJsonObject& object)
{
    const QString id = object.value(QLatin1StringView("id")).toString();
    return id.size() > kMaxIdLength || id.trimmed().isEmpty() ? QString() : id;
}

[[nodiscard]] QString artistsOf(const QJsonObject& song)
{
    QStringList artists;
    for (const QJsonValue& entry : song.value(QLatin1StringView("artists")).toArray()) {
        const QString artist = textOf(entry, kMaxTextLength);
        if (!artist.isEmpty() && artists.size() < kMaxArtists) {
            artists.append(artist);
        }
    }
    return artists.join(QStringLiteral(", ")).left(kMaxTextLength);
}

[[nodiscard]] double secondsOf(const QJsonObject& song)
{
    const double length = song.value(QLatin1StringView("durationMs")).toDouble();
    return length > 0 && length <= static_cast<double>(kLongestSong.count()) ? length / 1000.0 : 0;
}

[[nodiscard]] QString artworkUrlOf(const QJsonObject& song, const QString& baseUrl)
{
    const QString url = song.value(QLatin1StringView("artworkUrl")).toString();
    return mayFetchPicture(url, baseUrl) ? url : QString();
}

[[nodiscard]] std::optional<Track> songOf(const QJsonObject& object, const AddonHost& host)
{
    const QString id = idOf(object);
    Track song;
    song.title = textOf(object.value(QLatin1StringView("title")), kMaxTextLength);
    song.artist = artistsOf(object);
    if (id.isEmpty() || song.title.isEmpty() || song.artist.isEmpty()) {
        return std::nullopt;
    }
    song.album = textOf(object.value(QLatin1StringView("album")), kMaxTextLength);
    song.durationSeconds = secondsOf(object);
    song.durationText = songLengthText(song.durationSeconds);
    song.artworkUrl = artworkUrlOf(object, host.baseUrl);
    song.sourceKind = QStringLiteral("remote");
    song.origin = AddonOrigin;
    song.sourceUrl = addonSongSourceUrl({host.addonId, id});
    return song;
}

[[nodiscard]] QList<Track> songsOf(const QJsonArray& entries, const AddonHost& host)
{
    QList<Track> songs;
    QSet<QString> seen;
    for (const QJsonValue& entry : entries) {
        if (songs.size() == MaxSongsPerRow) {
            break;
        }
        const std::optional<Track> song = songOf(entry.toObject(), host);
        if (song && !seen.contains(song->sourceUrl)) {
            seen.insert(song->sourceUrl);
            songs.append(*song);
        }
    }
    return songs;
}

} // namespace

std::optional<QList<AddonRow>> parseHomeRows(const QByteArray& body, const AddonHost& host)
{
    const QJsonValue entries = QJsonDocument::fromJson(body).object().value(QLatin1StringView("rows"));
    if (!entries.isArray()) {
        return std::nullopt;
    }
    QList<AddonRow> rows;
    QSet<QString> seen;
    for (const QJsonValue& entry : entries.toArray()) {
        if (rows.size() == MaxRows) {
            break;
        }
        const QJsonObject object = entry.toObject();
        AddonRow row;
        row.id = idOf(object);
        row.title = textOf(object.value(QLatin1StringView("title")), kMaxRowTitleLength);
        if (row.id.isEmpty() || row.title.isEmpty() || seen.contains(row.id)) {
            continue;
        }
        row.songs = songsOf(object.value(QLatin1StringView("songs")).toArray(), host);
        if (!row.songs.isEmpty()) {
            seen.insert(row.id);
            rows.append(row);
        }
    }
    return rows;
}

} // namespace lmp::core::addon
