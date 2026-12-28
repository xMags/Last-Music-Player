#include "core/podcasts/PodcastAccountSync.h"

#include "core/catalog/CatalogValues.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QLoggingCategory>

#include <optional>
#include <utility>

namespace lmp::core::podcasts {

namespace {

namespace values = catalog::catalog_values;

Q_LOGGING_CATEGORY(lcSync, "lmp.podcasts.sync")

constexpr QLatin1StringView kEpisodeTrackPrefix{"episode:"};

[[nodiscard]] QJsonObject objectIn(const QJsonValue& entry, const char* key)
{
    return entry.toObject().value(QLatin1StringView(key)).toObject();
}

[[nodiscard]] QDateTime timeIn(const QJsonValue& entry, const char* key)
{
    return QDateTime::fromString(values::text(entry.toObject(), key), Qt::ISODateWithMs);
}

[[nodiscard]] QByteArray jsonOf(const QJsonObject& object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

// What is left out stays as the service knows it.
[[nodiscard]] QByteArray followBody(const QString& id, const catalog::CatalogItem& podcast)
{
    const QJsonObject show{{QLatin1StringView("id"), id},
                           {QLatin1StringView("name"), podcast.title},
                           {QLatin1StringView("host"), podcast.subtitle},
                           {QLatin1StringView("about"), podcast.description},
                           {QLatin1StringView("topic"), podcast.genreNames.value(0)},
                           {QLatin1StringView("artworkUrl"), podcast.artworkUrl},
                           {QLatin1StringView("episodeCount"), podcast.trackCount}};
    return jsonOf({{QLatin1StringView("show"), show}});
}

[[nodiscard]] QByteArray placeBody(const QString& id, const db::HeardEpisode& heard)
{
    const QJsonObject episode{{QLatin1StringView("id"), id},
                              {QLatin1StringView("showName"), heard.episode.artist},
                              {QLatin1StringView("title"), heard.episode.title},
                              {QLatin1StringView("about"), heard.episode.notes},
                              {QLatin1StringView("durationSec"), qRound(heard.episode.durationSeconds)},
                              {QLatin1StringView("artworkUrl"), heard.episode.artworkUrl}};
    return jsonOf({{QLatin1StringView("episode"), episode},
                   {QLatin1StringView("positionSec"), qRound(heard.place.positionSeconds)},
                   {QLatin1StringView("durationSec"), qRound(heard.place.durationSeconds)},
                   {QLatin1StringView("finished"), heard.place.isFinished},
                   {QLatin1StringView("at"), heard.place.updatedAt.toUTC().toString(Qt::ISODateWithMs)}});
}

[[nodiscard]] QList<db::FollowedPodcast> followedIn(const QJsonArray& entries)
{
    QList<db::FollowedPodcast> followed;
    for (const QJsonValue& entry : entries) {
        if (std::optional<catalog::CatalogItem> podcast = catalog::servicePodcast(objectIn(entry, "show"))) {
            followed.append({.podcast = std::move(*podcast), .followedAt = timeIn(entry, "followedAt")});
        }
    }
    return followed;
}

// The places, with the details of the episodes that have been started.
[[nodiscard]] QList<db::HeardEpisode> placesIn(const QJsonObject& library)
{
    QHash<QString, Track> details;
    for (const QJsonValue& entry : library.value(QLatin1StringView("unfinished")).toArray()) {
        if (const std::optional<Track> episode = catalog::serviceEpisode(entry.toObject())) {
            details.insert(episode->sourceUrl, *episode);
        }
    }
    QList<db::HeardEpisode> places;
    for (const QJsonValue& entry : library.value(QLatin1StringView("places")).toArray()) {
        const QJsonObject place = entry.toObject();
        const std::optional<Track> episode =
            catalog::trackOfServiceId(kEpisodeTrackPrefix + values::text(place, "episodeId"));
        const QDateTime updatedAt = timeIn(entry, "updatedAt");
        if (!episode || !updatedAt.isValid()) {
            continue;
        }
        places.append({.episode = details.value(episode->sourceUrl, *episode),
                       .place = {.positionSeconds = place.value(QLatin1StringView("positionSec")).toDouble(),
                                 .durationSeconds = place.value(QLatin1StringView("durationSec")).toDouble(),
                                 .isFinished = place.value(QLatin1StringView("finished")).toBool(),
                                 .updatedAt = updatedAt}});
    }
    return places;
}

} // namespace

PodcastAccountSync::PodcastAccountSync(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    connect(&m_deps.followed, &FollowedPodcasts::toggled, this, &PodcastAccountSync::sendFollowed);
    connect(&m_deps.places, &EpisodePlaces::kept, this, &PodcastAccountSync::sendPlace);
}

void PodcastAccountSync::refresh()
{
    if (!m_deps.isInUse()) {
        return;
    }
    m_deps.library().then(this, [this, changes = m_changes](const Answer& answer) {
        if (!answer) {
            qCInfo(lcSync) << "The account's podcasts did not load:" << answer.failure().detail;
        } else if (changes == m_changes && m_deps.isInUse()) {
            takeInLibrary(answer.value());
        }
    });
}

void PodcastAccountSync::sendFollowed(const catalog::CatalogItem& podcast, bool isFollowed)
{
    const std::optional<QString> id =
        catalog::servicePodcastId(podcast.collectionTarget.value_or(account::LibraryArtistIdentity{}));
    if (!id || !m_deps.isInUse()) {
        return;
    }
    const std::uint64_t change = ++m_changes;
    QFuture<Answer> sent = isFollowed ? m_deps.follow(*id, followBody(*id, podcast)) : m_deps.unfollow(*id);
    sent.then(this, [this, change, podcast, isFollowed](const Answer& answer) {
        if (answer) {
            return;
        }
        if (change == m_changes && m_deps.isInUse()) {
            m_deps.followed.takeBack(podcast, isFollowed);
        }
        emit followFailed();
    });
}

void PodcastAccountSync::sendPlace(const db::HeardEpisode& heard)
{
    const std::optional<catalog::ServiceBroadcast> broadcast = catalog::serviceBroadcastOf(heard.episode);
    if (!broadcast || !m_deps.isInUse()) {
        return;
    }
    m_deps.savePlace(broadcast->id, placeBody(broadcast->id, heard)).then(this, [](const Answer& answer) {
        if (!answer) {
            // The next one, a few seconds on, says more anyway.
            qCInfo(lcSync) << "The place in the episode was not sent:" << answer.failure().detail;
        }
    });
}

void PodcastAccountSync::takeInLibrary(const QByteArray& payload)
{
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    const QJsonValue shows = document.object().value(QLatin1StringView("shows"));
    if (!shows.isArray()) {
        return;
    }
    m_deps.followed.takeIn(followedIn(shows.toArray()));
    m_deps.places.takeIn(placesIn(document.object()));
}

} // namespace lmp::core::podcasts
