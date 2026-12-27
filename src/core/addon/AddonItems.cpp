#include "core/addon/AddonItems.h"

#include "core/addon/AddonContract.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/CatalogParser.h"
#include "core/catalog/ContentLanguages.h"
#include "core/model/SongLength.h"
#include "core/stations/StationSound.h"

#include <QLatin1StringView>
#include <QSet>
#include <QStringList>

#include <chrono>
#include <utility>

namespace lmp::core::addon {

namespace {

constexpr qsizetype kMaxIdLength = 200;
constexpr qsizetype kMaxArtists = 10;
constexpr qsizetype kMaxLanguages = 3;
constexpr qsizetype kMaxStationTags = 12;
constexpr int kFirstYear = 1000;
constexpr int kLastYear = 9999;
constexpr std::chrono::milliseconds kLongestSong{std::chrono::hours(24)};

[[nodiscard]] QStringList namesOf(const QJsonValue& entries, qsizetype limit)
{
    QStringList names;
    for (const QJsonValue& entry : entries.toArray()) {
        const QString name = textOf(entry, MaxTextLength);
        if (!name.isEmpty() && names.size() < limit) {
            names.append(name);
        }
    }
    return names;
}

[[nodiscard]] QString artistNames(const QJsonObject& object)
{
    return namesOf(object.value(QLatin1StringView("artists")), kMaxArtists)
        .join(QStringLiteral(", "))
        .left(MaxTextLength);
}

[[nodiscard]] double secondsOf(const QJsonObject& object)
{
    const double length = object.value(QLatin1StringView("durationMs")).toDouble();
    return length > 0 && length <= static_cast<double>(kLongestSong.count()) ? length / 1000.0 : 0;
}

[[nodiscard]] QString artworkUrlOf(const QJsonObject& object, const QString& baseUrl)
{
    const QString url = object.value(QLatin1StringView("artworkUrl")).toString();
    return mayFetchPicture(url, baseUrl) ? url : QString();
}

// What songs, episodes and stations have in common. Nothing without an id,
// a title and somebody it is by.
[[nodiscard]] std::optional<Track> trackOf(const QJsonObject& object, const AddonHost& host, AddonSongKind kind,
                                           const QString& title, const QString& artist)
{
    const QString id = idOf(object);
    if (id.isEmpty() || title.isEmpty() || artist.isEmpty()) {
        return std::nullopt;
    }
    Track track;
    track.title = title;
    track.artist = artist;
    track.artworkUrl = artworkUrlOf(object, host.baseUrl);
    track.sourceKind = QStringLiteral("remote");
    track.origin = AddonOrigin;
    track.sourceUrl = addonSongSourceUrl({host.addonId, id, kind});
    return track;
}

void setLength(Track& track, double seconds)
{
    track.durationSeconds = seconds;
    track.durationText = songLengthText(seconds);
}

[[nodiscard]] std::optional<Track> songOf(const QJsonObject& object, const AddonHost& host)
{
    std::optional<Track> song = trackOf(object, host, AddonSongKind::Song,
                                        textOf(object.value(QLatin1StringView("title")), MaxTextLength),
                                        artistNames(object));
    if (!song) {
        return std::nullopt;
    }
    song->album = textOf(object.value(QLatin1StringView("album")), MaxTextLength);
    song->artistCatalogId = object.value(QLatin1StringView("artistId")).toString().left(kMaxIdLength);
    song->albumCatalogId = object.value(QLatin1StringView("albumId")).toString().left(kMaxIdLength);
    setLength(*song, secondsOf(object));
    return song;
}

[[nodiscard]] std::optional<Track> episodeOf(const QJsonObject& object, const AddonHost& host)
{
    const QString podcast = textOf(object.value(QLatin1StringView("podcast")), MaxTextLength);
    std::optional<Track> episode = trackOf(object, host, AddonSongKind::Episode,
                                           textOf(object.value(QLatin1StringView("title")), MaxTextLength), podcast);
    if (!episode) {
        return std::nullopt;
    }
    episode->album = podcast;
    episode->albumCatalogId = object.value(QLatin1StringView("podcastId")).toString().left(kMaxIdLength);
    episode->dateAdded = object.value(QLatin1StringView("publishedOn")).toString().left(10);
    setLength(*episode, secondsOf(object));
    return episode;
}

[[nodiscard]] std::optional<Track> stationOf(const QJsonObject& object, const AddonHost& host)
{
    const QString name = textOf(object.value(QLatin1StringView("name")), MaxTextLength);
    const QString line = stations::stationLine(
        namesOf(object.value(QLatin1StringView("languages")), kMaxLanguages),
        namesOf(object.value(QLatin1StringView("tags")), kMaxStationTags));
    const QString country =
        catalog::regionDisplayName(textOf(object.value(QLatin1StringView("country")), MaxTextLength));
    const QString about = line.isEmpty() ? country : line;
    return trackOf(object, host, AddonSongKind::Station, name, about.isEmpty() ? name : about);
}

[[nodiscard]] catalog::ReleaseKind releaseKindOf(const QJsonObject& object)
{
    const QString kind = object.value(QLatin1StringView("kind")).toString();
    if (kind == QLatin1StringView("single")) {
        return catalog::ReleaseKind::Single;
    }
    return kind == QLatin1StringView("ep") ? catalog::ReleaseKind::Ep : catalog::ReleaseKind::None;
}

[[nodiscard]] QString yearOf(const QJsonObject& object)
{
    const int year = object.value(QLatin1StringView("year")).toInt();
    return year >= kFirstYear && year <= kLastYear ? QString::number(year) : QString();
}

// What albums, artists and lists have in common: `name` is what they are
// called. Nothing without an id and a name.
[[nodiscard]] std::optional<catalog::CatalogItem> itemOf(const QJsonObject& object, const AddonHost& host,
                                                         AddonItemKind kind, const QString& name)
{
    const QString id = idOf(object);
    if (id.isEmpty() || name.isEmpty()) {
        return std::nullopt;
    }
    const account::LibraryArtistIdentity identity = addonPageIdentity({host.addonId, kind, id}, name);
    catalog::CatalogItem item;
    item.catalogId = id;
    item.title = name;
    item.artworkUrl = artworkUrlOf(object, host.baseUrl);
    item.sourceUrl = identity.sourceUrl;
    item.description = paragraphsOf(object.value(QLatin1StringView("description")), MaxDescriptionLength);
    if (kind == AddonItemKind::Artist) {
        item.artistTarget = catalog::ArtistPageTarget{identity, {}};
    } else {
        item.collectionTarget = identity;
    }
    return item;
}

template <typename Entry, typename Read>
[[nodiscard]] QList<Entry> listOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit, Read read)
{
    QList<Entry> list;
    QSet<QString> seen;
    for (const QJsonValue& value : entries.toArray()) {
        if (list.size() == limit) {
            break;
        }
        std::optional<Entry> entry = read(value.toObject(), host);
        if (entry && !seen.contains(entry->sourceUrl)) {
            seen.insert(entry->sourceUrl);
            list.append(std::move(*entry));
        }
    }
    return list;
}

} // namespace

QString textOf(const QJsonValue& value, qsizetype maxLength)
{
    return value.toString().simplified().left(maxLength).trimmed();
}

QString paragraphsOf(const QJsonValue& value, qsizetype maxLength)
{
    return value.toString().left(maxLength).trimmed();
}

QString idOf(const QJsonObject& object)
{
    const QString id = object.value(QLatin1StringView("id")).toString();
    return id.size() > kMaxIdLength || id.trimmed().isEmpty() ? QString() : id;
}

QList<Track> songsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<Track>(entries, host, limit, &songOf);
}

QList<Track> episodesOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<Track>(entries, host, limit, &episodeOf);
}

QList<Track> stationsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<Track>(entries, host, limit, &stationOf);
}

QList<catalog::CatalogItem> albumsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<catalog::CatalogItem>(entries, host, limit, &albumOf);
}

QList<catalog::CatalogItem> artistsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<catalog::CatalogItem>(entries, host, limit, &artistOf);
}

QList<catalog::CatalogItem> playlistsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<catalog::CatalogItem>(entries, host, limit, &playlistOf);
}

QList<catalog::CatalogItem> podcastsOf(const QJsonValue& entries, const AddonHost& host, qsizetype limit)
{
    return listOf<catalog::CatalogItem>(entries, host, limit, &podcastOf);
}

std::optional<catalog::CatalogItem> albumOf(const QJsonObject& object, const AddonHost& host)
{
    std::optional<catalog::CatalogItem> album = itemOf(object, host, AddonItemKind::Album,
                                                       textOf(object.value(QLatin1StringView("title")), MaxTextLength));
    if (!album) {
        return std::nullopt;
    }
    album->type = catalog::ResourceType::Album;
    album->subtitle = artistNames(object);
    album->releaseDate = yearOf(object);
    return catalog::withReleaseKind(std::move(*album), releaseKindOf(object));
}

std::optional<catalog::CatalogItem> artistOf(const QJsonObject& object, const AddonHost& host)
{
    std::optional<catalog::CatalogItem> artist = itemOf(object, host, AddonItemKind::Artist,
                                                        textOf(object.value(QLatin1StringView("name")), MaxTextLength));
    if (artist) {
        artist->type = catalog::ResourceType::Artist;
    }
    return artist;
}

std::optional<catalog::CatalogItem> playlistOf(const QJsonObject& object, const AddonHost& host)
{
    std::optional<catalog::CatalogItem> playlist = itemOf(
        object, host, AddonItemKind::Playlist, textOf(object.value(QLatin1StringView("title")), MaxTextLength));
    if (!playlist) {
        return std::nullopt;
    }
    playlist->type = catalog::ResourceType::Playlist;
    playlist->subtitle = textOf(object.value(QLatin1StringView("owner")), MaxTextLength);
    playlist->trackCount = qMax(0, object.value(QLatin1StringView("songCount")).toInt());
    return playlist;
}

std::optional<catalog::CatalogItem> podcastOf(const QJsonObject& object, const AddonHost& host)
{
    std::optional<catalog::CatalogItem> podcast = itemOf(
        object, host, AddonItemKind::Podcast, textOf(object.value(QLatin1StringView("title")), MaxTextLength));
    if (!podcast) {
        return std::nullopt;
    }
    podcast->type = catalog::ResourceType::Playlist;
    podcast->subtitle = textOf(object.value(QLatin1StringView("author")), MaxTextLength);
    return podcast;
}

bool isSameName(const QString& left, const QString& right)
{
    return left.trimmed().compare(right.trimmed(), Qt::CaseInsensitive) == 0;
}

QList<catalog::CatalogItem> songCards(const QList<Track>& songs)
{
    QList<catalog::CatalogItem> cards;
    cards.reserve(songs.size());
    for (const Track& song : songs) {
        catalog::CatalogItem card;
        card.catalogId = song.sourceUrl;
        card.type = catalog::ResourceType::Song;
        card.title = song.title;
        card.subtitle = song.artist;
        card.artworkUrl = song.artworkUrl;
        card.sourceUrl = song.sourceUrl;
        card.track = song;
        cards.append(card);
    }
    return cards;
}

} // namespace lmp::core::addon
