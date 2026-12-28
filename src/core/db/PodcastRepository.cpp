#include "core/db/PodcastRepository.h"

#include "core/addon/AddonItemIdentity.h"
#include "core/db/SqlTransaction.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QLatin1StringView>

namespace lmp::core::db {

namespace {

namespace tx = sql_transaction;

constexpr char kPlaceColumns[] = "PositionSeconds, DurationSeconds, IsFinished, UpdatedAt, Episode";

constexpr char kSavePlaceSql[] =
    "INSERT INTO EpisodePlaces "
    "(AccountId, EpisodeUrl, Episode, PositionSeconds, DurationSeconds, IsFinished, UpdatedAt) "
    "VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7) "
    "ON CONFLICT(AccountId, EpisodeUrl) DO UPDATE SET Episode=excluded.Episode, "
    "PositionSeconds=excluded.PositionSeconds, DurationSeconds=excluded.DurationSeconds, "
    "IsFinished=excluded.IsFinished, UpdatedAt=excluded.UpdatedAt;";

constexpr char kForgetOldPlacesSql[] =
    "DELETE FROM EpisodePlaces WHERE AccountId=?1 AND EpisodeUrl NOT IN "
    "(SELECT EpisodeUrl FROM EpisodePlaces WHERE AccountId=?1 ORDER BY UpdatedAt DESC, EpisodeUrl LIMIT ?2);";

constexpr char kFollowSql[] =
    "INSERT INTO FollowedPodcasts (AccountId, PodcastUrl, Podcast, FollowedAt) VALUES (?1, ?2, ?3, ?4) "
    "ON CONFLICT(AccountId, PodcastUrl) DO UPDATE SET Podcast=excluded.Podcast, FollowedAt=excluded.FollowedAt;";

constexpr QLatin1StringView kTitle{"title"};
constexpr QLatin1StringView kHost{"host"};
constexpr QLatin1StringView kDescription{"description"};
constexpr QLatin1StringView kTopic{"topic"};
constexpr QLatin1StringView kArtworkUrl{"artworkUrl"};
constexpr QLatin1StringView kEpisodeCount{"episodeCount"};

[[nodiscard]] QString jsonText(const QJsonObject& object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

[[nodiscard]] QJsonObject objectIn(const QString& text)
{
    return QJsonDocument::fromJson(text.toUtf8()).object();
}

[[nodiscard]] QString podcastText(const catalog::CatalogItem& podcast)
{
    return jsonText({{kTitle, podcast.title},
                     {kHost, podcast.subtitle},
                     {kDescription, podcast.description},
                     {kTopic, podcast.genreNames.value(0)},
                     {kArtworkUrl, podcast.artworkUrl},
                     {kEpisodeCount, podcast.trackCount}});
}

[[nodiscard]] catalog::CatalogItem podcastFrom(const QString& url, const QString& text)
{
    const QJsonObject object = objectIn(text);
    catalog::CatalogItem podcast;
    podcast.type = catalog::ResourceType::Playlist;
    podcast.title = object.value(kTitle).toString();
    podcast.subtitle = object.value(kHost).toString();
    podcast.description = object.value(kDescription).toString();
    podcast.artworkUrl = object.value(kArtworkUrl).toString();
    podcast.trackCount = object.value(kEpisodeCount).toInt();
    podcast.sourceUrl = url;
    if (const QString topic = object.value(kTopic).toString(); !topic.isEmpty()) {
        podcast.genreNames = {topic};
    }
    if (const std::optional<addon::AddonItemIdentity> identity = addon::addonItemOfUrl(url)) {
        podcast.catalogId = identity->itemId;
        podcast.collectionTarget = addon::addonPageIdentity(*identity, podcast.title);
    }
    return podcast;
}

[[nodiscard]] podcasts::EpisodePlace placeFrom(const SqliteStatement& row)
{
    return {.positionSeconds = row.columnDouble(0),
            .durationSeconds = row.columnDouble(1),
            .isFinished = row.columnInt64(2) != 0,
            .updatedAt = QDateTime::fromMSecsSinceEpoch(row.columnInt64(3))};
}

[[nodiscard]] HeardEpisode heardFrom(const SqliteStatement& row)
{
    return {.episode = Track::fromSnapshotJson(objectIn(row.columnText(4))), .place = placeFrom(row)};
}

} // namespace

PodcastRepository::PodcastRepository(Database& database)
    : m_connection(database.connection())
{
}

QList<HeardEpisode> PodcastRepository::places(const QString& account)
{
    Result<SqliteStatement> prepared = m_connection.prepare(
        QByteArray("SELECT ") + kPlaceColumns
        + " FROM EpisodePlaces WHERE AccountId=?1 ORDER BY UpdatedAt DESC, EpisodeUrl;");
    if (!prepared) {
        return {};
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, account);
    QList<HeardEpisode> places;
    while (statement.step().valueOr(false)) {
        places.append(heardFrom(statement));
    }
    return places;
}

QHash<QString, podcasts::EpisodePlace> PodcastRepository::placesByUrl(const QString& account)
{
    Result<SqliteStatement> prepared =
        m_connection.prepare("SELECT PositionSeconds, DurationSeconds, IsFinished, UpdatedAt, EpisodeUrl "
                             "FROM EpisodePlaces WHERE AccountId=?1;");
    if (!prepared) {
        return {};
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, account);
    QHash<QString, podcasts::EpisodePlace> places;
    while (statement.step().valueOr(false)) {
        places.insert(statement.columnText(4), placeFrom(statement));
    }
    return places;
}

std::optional<HeardEpisode> PodcastRepository::placeOf(const QString& account, const Track& episode)
{
    Result<SqliteStatement> prepared = m_connection.prepare(
        QByteArray("SELECT ") + kPlaceColumns + " FROM EpisodePlaces WHERE AccountId=?1 AND EpisodeUrl=?2;");
    if (!prepared) {
        return std::nullopt;
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, account);
    statement.bindText(2, episode.sourceUrl);
    return statement.step().valueOr(false) ? std::optional(heardFrom(statement)) : std::nullopt;
}

Result<void> PodcastRepository::savePlace(const QString& account, const HeardEpisode& heard)
{
    Result<SqliteStatement> prepared = m_connection.prepare(kSavePlaceSql);
    if (!prepared) {
        return prepared.failure();
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, account);
    statement.bindText(2, heard.episode.sourceUrl);
    statement.bindText(3, jsonText(heard.episode.toSnapshotJson()));
    statement.bindDouble(4, heard.place.positionSeconds);
    statement.bindDouble(5, heard.place.durationSeconds);
    statement.bindInt64(6, heard.place.isFinished ? 1 : 0);
    statement.bindInt64(7, heard.place.updatedAt.toMSecsSinceEpoch());
    return statement.run();
}

Result<void> PodcastRepository::forgetOldPlaces(const QString& account, int count)
{
    Result<SqliteStatement> prepared = m_connection.prepare(kForgetOldPlacesSql);
    if (!prepared) {
        return prepared.failure();
    }
    prepared.value().bindText(1, account);
    prepared.value().bindInt64(2, count);
    return prepared.value().run();
}

QList<FollowedPodcast> PodcastRepository::followed(const QString& account)
{
    Result<SqliteStatement> prepared =
        m_connection.prepare("SELECT PodcastUrl, Podcast, FollowedAt FROM FollowedPodcasts WHERE AccountId=?1 "
                             "ORDER BY FollowedAt DESC, PodcastUrl;");
    if (!prepared) {
        return {};
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, account);
    QList<FollowedPodcast> podcasts;
    while (statement.step().valueOr(false)) {
        podcasts.append({.podcast = podcastFrom(statement.columnText(0), statement.columnText(1)),
                         .followedAt = QDateTime::fromMSecsSinceEpoch(statement.columnInt64(2))});
    }
    return podcasts;
}

Result<void> PodcastRepository::follow(const QString& account, const FollowedPodcast& followed)
{
    Result<SqliteStatement> prepared = m_connection.prepare(kFollowSql);
    if (!prepared) {
        return prepared.failure();
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, account);
    statement.bindText(2, followed.podcast.sourceUrl);
    statement.bindText(3, podcastText(followed.podcast));
    statement.bindInt64(4, followed.followedAt.toMSecsSinceEpoch());
    return statement.run();
}

Result<void> PodcastRepository::unfollow(const QString& account, const QString& podcastUrl)
{
    Result<SqliteStatement> prepared =
        m_connection.prepare("DELETE FROM FollowedPodcasts WHERE AccountId=?1 AND PodcastUrl=?2;");
    if (!prepared) {
        return prepared.failure();
    }
    prepared.value().bindText(1, account);
    prepared.value().bindText(2, podcastUrl);
    return prepared.value().run();
}

Result<void> PodcastRepository::replaceFollowed(const QString& account, const QList<FollowedPodcast>& followed)
{
    if (const Result<void> begun = m_connection.exec("BEGIN IMMEDIATE;"); !begun) {
        return begun;
    }
    Result<SqliteStatement> cleared = m_connection.prepare("DELETE FROM FollowedPodcasts WHERE AccountId=?1;");
    if (!cleared) {
        return tx::rollbackWith(m_connection, cleared.failure());
    }
    cleared.value().bindText(1, account);
    if (const Result<void> ran = cleared.value().run(); !ran) {
        return tx::rollbackWith(m_connection, ran.failure());
    }
    for (const FollowedPodcast& podcast : followed) {
        if (const Result<void> saved = follow(account, podcast); !saved) {
            return tx::rollbackWith(m_connection, saved.failure());
        }
    }
    const Result<void> committed = m_connection.exec("COMMIT;");
    return committed ? committed : tx::rollbackWith(m_connection, committed.failure());
}

} // namespace lmp::core::db
