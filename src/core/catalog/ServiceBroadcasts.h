#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/async/Result.h"
#include "core/catalog/BroadcastSource.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QUrl>
#include <QtGlobal>

#include <optional>

// Live radio and podcasts of the built-in account service, which answers in a
// shape of its own. A chosen server's are read by parseStations() and
// parsePodcasts().
//
// A station has the address that Radiometa's have, the app's own for a station.
namespace lmp::core::catalog {

struct ServiceBroadcast {
    enum class Kind : quint8 { Station, Episode };

    Kind kind = Kind::Station;
    // What the service calls it.
    QString id;

    friend bool operator==(const ServiceBroadcast&, const ServiceBroadcast&) = default;
};

// Nothing for a song, and for what another source offers.
[[nodiscard]] std::optional<ServiceBroadcast> serviceBroadcastOf(const Track& track);
// An episode of the service, which has no place for it among the liked songs.
[[nodiscard]] bool isServiceEpisode(const Track& track);
// The id under which the account's apps hand a broadcast to each other, and the
// track such an id stands for: only what identifies it, without title or picture.
[[nodiscard]] QString serviceTrackId(const ServiceBroadcast& broadcast);
[[nodiscard]] std::optional<Track> trackOfServiceId(const QString& trackId);

// The page of a podcast of the account's server, under the id it has there.
[[nodiscard]] account::LibraryArtistIdentity accountPodcast(const QString& id, const QString& name);
// The page of an episode's podcast; nothing when its source names none.
[[nodiscard]] std::optional<account::LibraryArtistIdentity> podcastOf(const Track& episode);
// The id of such a podcast; nothing for the page of anything else.
[[nodiscard]] std::optional<QString> servicePodcastId(const account::LibraryArtistIdentity& identity);

[[nodiscard]] Result<QList<Track>> parseServiceStations(const QByteArray& payload);
[[nodiscard]] Result<QList<CatalogItem>> parseServicePodcasts(const QByteArray& payload);
[[nodiscard]] Result<PodcastChart> parseServicePodcastChart(const QByteArray& payload);
[[nodiscard]] Result<QList<Track>> parseServiceEpisodes(const QByteArray& payload);
// A podcast with some of its episodes, the newest first. Its trackCount is how
// many there are.
[[nodiscard]] Result<Detail> parseServicePodcast(const QByteArray& payload);

// One podcast or episode as the service writes it; nothing for one without an id or a name.
[[nodiscard]] std::optional<CatalogItem> servicePodcast(const QJsonObject& object);
[[nodiscard]] std::optional<Track> serviceEpisode(const QJsonObject& object);

struct BroadcastAddress {
    // Where the station or the podcast's publisher sends it from.
    QUrl own;
    // The same through the service: a signed stream link.
    QString relay;
    // A station that sends nothing at the moment.
    bool isQuiet = false;
};

[[nodiscard]] Result<BroadcastAddress> parseBroadcastAddress(const QByteArray& payload);

} // namespace lmp::core::catalog
