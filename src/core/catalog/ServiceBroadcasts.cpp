#include "core/catalog/ServiceBroadcasts.h"

#include "core/addon/AddonItemIdentity.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/catalog/CatalogParser.h"
#include "core/catalog/CatalogValues.h"
#include "core/model/SongLength.h"
#include "core/net/ArtworkUrl.h"
#include "core/radiometa/StationList.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1StringView>
#include <QRegularExpression>

#include <utility>

namespace lmp::core::catalog {

namespace {

namespace values = catalog_values;

// Takes an addon's place in the address of an episode or a podcast. The id of
// an addon is always a UUID.
constexpr QLatin1StringView ServiceId{"account"};
constexpr QLatin1StringView StationPrefix{"station:"};
constexpr QLatin1StringView EpisodePrefix{"episode:"};
// "2026-12-28", the start of a full date.
constexpr qsizetype DayLength = 10;

[[nodiscard]] Failure unreadable()
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("This list could not be read."));
}

// It begins with the id of its podcast: "4021-0a1b2c3d".
[[nodiscard]] bool isEpisodeId(const QString& id)
{
    static const QRegularExpression pattern(QStringLiteral(R"(\A[0-9]+-[0-9a-z]+\z)"));
    return pattern.match(id).hasMatch();
}

[[nodiscard]] Track trackFor(const ServiceBroadcast& broadcast)
{
    const bool isStation = broadcast.kind == ServiceBroadcast::Kind::Station;
    Track track;
    track.remoteId = serviceTrackId(broadcast);
    track.sourceKind = QStringLiteral("remote");
    track.origin = QStringLiteral("account");
    track.sourceLabel = QStringLiteral("Account");
    track.sourceUrl = addon::addonSongSourceUrl(
        {.addonId = isStation ? QString(radiometa::RadiometaId) : QString(ServiceId),
         .songId = broadcast.id,
         .kind = isStation ? addon::AddonSongKind::Station : addon::AddonSongKind::Episode});
    if (!isStation) {
        track.albumCatalogId = broadcast.id.section(QLatin1Char('-'), 0, 0);
    }
    return track;
}

[[nodiscard]] QString artworkOf(const QJsonObject& object)
{
    return net::durableAccountArtworkUrl(values::text(object, "artworkUrl"));
}

[[nodiscard]] std::optional<Track> stationOf(const QJsonObject& object)
{
    std::optional<Track> station = trackOfServiceId(StationPrefix + values::text(object, "id"));
    const QString name = values::text(object, "name");
    if (!station || name.isEmpty()) {
        return std::nullopt;
    }
    station->title = name;
    station->artist = values::textOr(object, "about", name);
    station->genre = values::text(object, "sound");
    station->artworkUrl = artworkOf(object);
    return station;
}

[[nodiscard]] QList<CatalogItem> podcastsIn(const QJsonArray& entries)
{
    QList<CatalogItem> podcasts;
    for (const QJsonValue& entry : entries) {
        if (std::optional<CatalogItem> podcast = servicePodcast(entry.toObject())) {
            podcasts.append(std::move(*podcast));
        }
    }
    return podcasts;
}

[[nodiscard]] QList<Track> episodesIn(const QJsonArray& entries)
{
    QList<Track> episodes;
    for (const QJsonValue& entry : entries) {
        if (std::optional<Track> episode = serviceEpisode(entry.toObject())) {
            episodes.append(std::move(*episode));
        }
    }
    return episodes;
}

[[nodiscard]] QList<PodcastTopic> topicsIn(const QJsonArray& entries)
{
    QList<PodcastTopic> topics;
    for (const QJsonValue& entry : entries) {
        PodcastTopic topic{values::text(entry.toObject(), "id"), values::text(entry.toObject(), "name")};
        if (!topic.id.isEmpty() && !topic.name.isEmpty()) {
            topics.append(std::move(topic));
        }
    }
    return topics;
}

} // namespace

std::optional<ServiceBroadcast> serviceBroadcastOf(const Track& track)
{
    if (const std::optional<QString> station = radiometa::directoryStationId(track)) {
        return ServiceBroadcast{ServiceBroadcast::Kind::Station, *station};
    }
    const std::optional<addon::AddonSongIdentity> identity = addon::addonSongIdentity(track);
    const bool isOurEpisode =
        identity && identity->kind == addon::AddonSongKind::Episode && identity->addonId == ServiceId;
    if (!isOurEpisode) {
        return std::nullopt;
    }
    return ServiceBroadcast{ServiceBroadcast::Kind::Episode, identity->songId};
}

bool isServiceEpisode(const Track& track)
{
    const std::optional<ServiceBroadcast> broadcast = serviceBroadcastOf(track);
    return broadcast && broadcast->kind == ServiceBroadcast::Kind::Episode;
}

QString serviceTrackId(const ServiceBroadcast& broadcast)
{
    const bool isStation = broadcast.kind == ServiceBroadcast::Kind::Station;
    return (isStation ? StationPrefix : EpisodePrefix) + broadcast.id;
}

std::optional<Track> trackOfServiceId(const QString& trackId)
{
    if (trackId.startsWith(StationPrefix)) {
        Track station = trackFor({ServiceBroadcast::Kind::Station, trackId.sliced(StationPrefix.size())});
        return radiometa::directoryStationId(station) ? std::optional(std::move(station)) : std::nullopt;
    }
    if (trackId.startsWith(EpisodePrefix) && isEpisodeId(trackId.sliced(EpisodePrefix.size()))) {
        return trackFor({ServiceBroadcast::Kind::Episode, trackId.sliced(EpisodePrefix.size())});
    }
    return std::nullopt;
}

account::LibraryArtistIdentity accountPodcast(const QString& id, const QString& name)
{
    return addon::addonPageIdentity({QString(ServiceId), addon::AddonItemKind::Podcast, id}, name);
}

std::optional<account::LibraryArtistIdentity> podcastOf(const Track& episode)
{
    if (episode.origin != ServiceId) {
        return addon::addonAlbumOf(episode);
    }
    return episode.albumCatalogId.isEmpty() ? std::nullopt
                                            : std::optional(accountPodcast(episode.albumCatalogId, episode.album));
}

std::optional<QString> servicePodcastId(const account::LibraryArtistIdentity& identity)
{
    const std::optional<addon::AddonItemIdentity> item = addon::addonItemIdentity(identity);
    const bool isOurPodcast =
        item && item->kind == addon::AddonItemKind::Podcast && item->addonId == ServiceId && !item->itemId.isEmpty();
    return isOurPodcast ? std::optional(item->itemId) : std::nullopt;
}

Result<QList<Track>> parseServiceStations(const QByteArray& payload)
{
    const QJsonValue entries = QJsonDocument::fromJson(payload).object().value(QLatin1StringView("stations"));
    if (!entries.isArray()) {
        return unreadable();
    }
    QList<Track> stations;
    for (const QJsonValue& entry : entries.toArray()) {
        if (std::optional<Track> station = stationOf(entry.toObject())) {
            stations.append(std::move(*station));
        }
    }
    return stations;
}

Result<QList<CatalogItem>> parseServicePodcasts(const QByteArray& payload)
{
    const QJsonValue entries = QJsonDocument::fromJson(payload).object().value(QLatin1StringView("shows"));
    if (!entries.isArray()) {
        return unreadable();
    }
    return podcastsIn(entries.toArray());
}

Result<PodcastChart> parseServicePodcastChart(const QByteArray& payload)
{
    const QJsonObject root = QJsonDocument::fromJson(payload).object();
    const QJsonValue shows = root.value(QLatin1StringView("shows"));
    if (!shows.isArray()) {
        return unreadable();
    }
    return PodcastChart{.topics = topicsIn(root.value(QLatin1StringView("topics")).toArray()),
                        .podcasts = podcastsIn(shows.toArray())};
}

Result<QList<Track>> parseServiceEpisodes(const QByteArray& payload)
{
    const QJsonValue entries = QJsonDocument::fromJson(payload).object().value(QLatin1StringView("episodes"));
    if (!entries.isArray()) {
        return unreadable();
    }
    return episodesIn(entries.toArray());
}

Result<Detail> parseServicePodcast(const QByteArray& payload)
{
    const QJsonObject root = QJsonDocument::fromJson(payload).object();
    const QJsonValue entries = root.value(QLatin1StringView("episodes"));
    std::optional<CatalogItem> podcast = servicePodcast(root.value(QLatin1StringView("show")).toObject());
    if (!podcast || !entries.isArray()) {
        return unreadable();
    }
    Detail page;
    page.item = std::move(*podcast);
    if (const int total = values::nonNegativeInteger(root.value(QLatin1StringView("total"))); total > 0) {
        page.item.trackCount = total;
    }
    page.tracks = episodesIn(entries.toArray());
    for (Track& episode : page.tracks) {
        if (episode.artist.isEmpty()) {
            episode.artist = episode.album = page.item.title;
        }
        if (episode.artworkUrl.isEmpty()) {
            episode.artworkUrl = page.item.artworkUrl;
        }
    }
    page.nextOffset = parseNextOffset(root.value(QLatin1StringView("nextOffset")));
    return page;
}

std::optional<CatalogItem> servicePodcast(const QJsonObject& object)
{
    const QString id = values::text(object, "id");
    const QString name = values::text(object, "name");
    if (id.isEmpty() || name.isEmpty()) {
        return std::nullopt;
    }
    CatalogItem podcast;
    podcast.catalogId = id;
    podcast.type = ResourceType::Playlist;
    podcast.title = name;
    podcast.subtitle = values::text(object, "host");
    podcast.description = values::text(object, "about");
    if (const QString topic = values::text(object, "topic"); !topic.isEmpty()) {
        podcast.genreNames = {topic};
    }
    podcast.artworkUrl = artworkOf(object);
    podcast.trackCount = values::nonNegativeInteger(object.value(QLatin1StringView("episodeCount")));
    podcast.collectionTarget = accountPodcast(id, name);
    podcast.sourceUrl = podcast.collectionTarget->sourceUrl;
    return podcast;
}

std::optional<Track> serviceEpisode(const QJsonObject& object)
{
    std::optional<Track> episode = trackOfServiceId(EpisodePrefix + values::text(object, "id"));
    const QString title = values::text(object, "title");
    if (!episode || title.isEmpty()) {
        return std::nullopt;
    }
    episode->title = title;
    episode->artist = values::text(object, "showName");
    episode->album = episode->artist;
    episode->artworkUrl = artworkOf(object);
    episode->notes = values::text(object, "about");
    episode->dateAdded = values::text(object, "publishedAt").left(DayLength);
    episode->durationSeconds = values::nonNegativeInteger(object.value(QLatin1StringView("durationSec")));
    episode->durationText = songLengthText(episode->durationSeconds);
    return episode;
}

Result<BroadcastAddress> parseBroadcastAddress(const QByteArray& payload)
{
    const QJsonObject root = QJsonDocument::fromJson(payload).object();
    const QUrl own(values::text(root, "url"), QUrl::StrictMode);
    if (own.scheme() != QLatin1StringView("https") || own.host().isEmpty()) {
        return Failure::of(FailureKind::NotFound, QStringLiteral("no address in the answer"));
    }
    return BroadcastAddress{.own = own,
                            .relay = values::text(root, "relayUrl"),
                            .isQuiet = root.value(QLatin1StringView("isQuiet")).toBool()};
}

} // namespace lmp::core::catalog
