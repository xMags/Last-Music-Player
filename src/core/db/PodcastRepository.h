#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/db/Database.h"
#include "core/model/Track.h"
#include "core/podcasts/EpisodePlace.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>

#include <optional>

namespace lmp::core::db {

// An episode that was played, and where it was left.
struct HeardEpisode {
    Track episode;
    podcasts::EpisodePlace place;

    friend bool operator==(const HeardEpisode&, const HeardEpisode&) = default;
};

struct FollowedPodcast {
    // Its page is named by collectionTarget.
    catalog::CatalogItem podcast;
    QDateTime followedAt;

    friend bool operator==(const FollowedPodcast&, const FollowedPodcast&) = default;
};

// The podcasts the listener follows and where they stopped in the episodes
// (the FollowedPodcasts and EpisodePlaces tables).
//
// `account` says whose: the id of an account, or empty for what the addons
// offer. Signing out of an account removes its rows.
//
// Not thread-safe. It works on the database's connection and belongs to the
// database's owner thread; that Database must outlive it.
class PodcastRepository {
public:
    explicit PodcastRepository(Database& database);

    // The latest first.
    [[nodiscard]] QList<HeardEpisode> places(const QString& account);
    // The same without the episodes, by their address.
    [[nodiscard]] QHash<QString, podcasts::EpisodePlace> placesByUrl(const QString& account);
    [[nodiscard]] std::optional<HeardEpisode> placeOf(const QString& account, const Track& episode);
    // Replaces the place kept for the same episode.
    [[nodiscard]] Result<void> savePlace(const QString& account, const HeardEpisode& heard);
    // Keeps the latest `count`.
    [[nodiscard]] Result<void> forgetOldPlaces(const QString& account, int count);

    // The latest first.
    [[nodiscard]] QList<FollowedPodcast> followed(const QString& account);
    [[nodiscard]] Result<void> follow(const QString& account, const FollowedPodcast& followed);
    [[nodiscard]] Result<void> unfollow(const QString& account, const QString& podcastUrl);
    // Follows exactly these.
    [[nodiscard]] Result<void> replaceFollowed(const QString& account, const QList<FollowedPodcast>& followed);

private:
    SqliteConnection& m_connection;
};

} // namespace lmp::core::db
