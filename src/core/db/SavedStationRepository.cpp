#include "core/db/SavedStationRepository.h"

#include "core/db/TrackRows.h"

#include <QByteArray>
#include <QJsonDocument>

namespace lmp::core::db {

namespace {

constexpr char kSaveSql[] =
    "INSERT INTO SavedStations (StationKey, Station, SavedAt) VALUES (?1, ?2, ?3) "
    "ON CONFLICT(StationKey) DO UPDATE SET Station=excluded.Station, SavedAt=excluded.SavedAt;";

// The links of addonSongSourceUrl() for stations.
constexpr char kIsLikedStation[] = "COALESCE(IsLiked,0)=1 AND SourceUrl LIKE 'https://%.addon.invalid/stations/%'";

} // namespace

SavedStationRepository::SavedStationRepository(Database& database)
    : m_connection(database.connection())
{
}

Result<void> SavedStationRepository::save(const SavedStation& station)
{
    Result<SqliteStatement> prepared = m_connection.prepare(kSaveSql);
    if (!prepared) {
        return prepared.failure();
    }
    SqliteStatement& statement = prepared.value();
    const QByteArray details = QJsonDocument(station.station.toSnapshotJson()).toJson(QJsonDocument::Compact);
    statement.bindText(1, station.key);
    statement.bindText(2, QString::fromUtf8(details));
    statement.bindInt64(3, station.savedAt.toMSecsSinceEpoch());
    return statement.run();
}

Result<void> SavedStationRepository::remove(const QString& key)
{
    Result<SqliteStatement> prepared = m_connection.prepare("DELETE FROM SavedStations WHERE StationKey=?1;");
    if (!prepared) {
        return prepared.failure();
    }
    prepared.value().bindText(1, key);
    return prepared.value().run();
}

QList<SavedStation> SavedStationRepository::load()
{
    Result<SqliteStatement> prepared =
        m_connection.prepare("SELECT StationKey, Station, SavedAt FROM SavedStations ORDER BY SavedAt, StationKey;");
    if (!prepared) {
        return {};
    }
    SqliteStatement& statement = prepared.value();
    QList<SavedStation> stations;
    while (statement.step().valueOr(false)) {
        const QJsonDocument details = QJsonDocument::fromJson(statement.columnText(1).toUtf8());
        stations.append({.key = statement.columnText(0),
                         .station = Track::fromSnapshotJson(details.object()),
                         .savedAt = QDateTime::fromMSecsSinceEpoch(statement.columnInt64(2))});
    }
    return stations;
}

QSet<QString> SavedStationRepository::keys()
{
    Result<SqliteStatement> prepared = m_connection.prepare("SELECT StationKey FROM SavedStations;");
    if (!prepared) {
        return {};
    }
    QSet<QString> keys;
    while (prepared.value().step().valueOr(false)) {
        keys.insert(prepared.value().columnText(0));
    }
    return keys;
}

QList<Track> SavedStationRepository::likedStations()
{
    const QByteArray sql = QByteArray("SELECT ") + track_rows::kJoinedTrackColumns + " FROM Tracks t WHERE "
        + kIsLikedStation + " ORDER BY t.Id;";
    Result<SqliteStatement> prepared = m_connection.prepare(sql);
    return prepared ? track_rows::readTracks(prepared.value()) : QList<Track>();
}

Result<void> SavedStationRepository::clearLikesOfStations()
{
    return m_connection.exec((QByteArray("UPDATE Tracks SET IsLiked=0 WHERE ") + kIsLikedStation + ';').constData());
}

} // namespace lmp::core::db
