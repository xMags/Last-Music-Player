#include "core/db/FoundDetailsRepository.h"

#include "core/db/SqlTransaction.h"
#include "core/model/CatalogSourceKey.h"

#include <QByteArray>
#include <QLatin1StringView>

namespace lmp::core::db {

namespace {

namespace tx = sql_transaction;

// The files a folder scan found; a downloaded song's details come with it.
constexpr char kScannedFile[] = "Tracks.SourceKind='local' AND COALESCE(Tracks.Provider,'')<>'download'";
constexpr char kNamesNoAlbum[] = "COALESCE(Tracks.Album,'') IN ('','Unknown Album')";

constexpr char kSaveSql[] =
    "INSERT INTO FoundDetails (Artist, Album, Title, FoundAlbum, ArtworkUrl, LookedUpAt) VALUES (?1, ?2, ?3, ?4, ?5, ?6) "
    "ON CONFLICT(Artist, Album, Title) DO UPDATE SET "
    "FoundAlbum=excluded.FoundAlbum, ArtworkUrl=excluded.ArtworkUrl, LookedUpAt=excluded.LookedUpAt;";

// Joins a file to its lookup. The title only counts when no album is known.
[[nodiscard]] QByteArray lookupOfFile()
{
    const QByteArray noAlbum(kNamesNoAlbum);
    return "FoundDetails.Artist=Tracks.Artist "
           "AND FoundDetails.Album=CASE WHEN " + noAlbum + " THEN '' ELSE Tracks.Album END "
           "AND FoundDetails.Title=CASE WHEN " + noAlbum + " THEN Tracks.Title ELSE '' END";
}

[[nodiscard]] QByteArray fillInCoversSql()
{
    return QByteArray("UPDATE Tracks SET ArtworkUrl=FoundDetails.ArtworkUrl FROM FoundDetails WHERE ") + kScannedFile
        + " AND COALESCE(Tracks.ArtworkUrl,'')='' AND FoundDetails.ArtworkUrl<>'' AND " + lookupOfFile() + ';';
}

[[nodiscard]] QByteArray fillInAlbumsSql()
{
    return QByteArray("UPDATE Tracks SET Album=FoundDetails.FoundAlbum FROM FoundDetails WHERE ") + kScannedFile
        + " AND " + kNamesNoAlbum + " AND FoundDetails.FoundAlbum<>'' AND " + lookupOfFile() + ';';
}

[[nodiscard]] QByteArray incompleteSql()
{
    const QByteArray noAlbum(kNamesNoAlbum);
    return "SELECT Artist, CASE WHEN " + noAlbum + " THEN '' ELSE Album END AS KnownAlbum, MIN(Title) "
           "FROM Tracks WHERE " + kScannedFile + " AND IsActive=1 "
           "AND COALESCE(Artist,'') NOT IN ('','Unknown Artist') AND COALESCE(Title,'')<>'' "
           "AND (COALESCE(ArtworkUrl,'')='' OR " + noAlbum + ") "
           "AND NOT EXISTS (SELECT 1 FROM FoundDetails WHERE " + lookupOfFile() + " AND FoundDetails.LookedUpAt>?1) "
           "GROUP BY Artist, KnownAlbum, CASE WHEN " + noAlbum + " THEN Title ELSE '' END "
           "ORDER BY MAX(DateAddedSortKey) DESC, Artist, KnownAlbum;";
}

} // namespace

FoundDetailsRepository::FoundDetailsRepository(Database& database)
    : m_connection(database.connection())
{
}

QList<AlbumLookup> FoundDetailsRepository::incomplete(const QDateTime& doneSince)
{
    Result<SqliteStatement> prepared = m_connection.prepare(incompleteSql());
    if (!prepared) {
        return {};
    }
    SqliteStatement& statement = prepared.value();
    statement.bindInt64(1, doneSince.toSecsSinceEpoch());

    QList<AlbumLookup> lookups;
    while (statement.step().valueOr(false)) {
        lookups.append({.artist = statement.columnText(0),
                        .album = statement.columnText(1),
                        .title = statement.columnText(2)});
    }
    return lookups;
}

Result<void> FoundDetailsRepository::save(const AlbumLookup& lookup, const QString& albumTitle,
                                          const QString& coverAddress, const QDateTime& when)
{
    if (const Result<void> begun = m_connection.exec("BEGIN IMMEDIATE;"); !begun) {
        return begun;
    }

    Result<SqliteStatement> prepared = m_connection.prepare(kSaveSql);
    if (!prepared) {
        return tx::rollbackWith(m_connection, prepared.failure());
    }
    SqliteStatement& statement = prepared.value();
    const QString none = QStringLiteral("");
    statement.bindText(1, lookup.artist);
    statement.bindText(2, lookup.album.isEmpty() ? none : lookup.album);
    statement.bindText(3, lookup.album.isEmpty() ? lookup.title : none);
    statement.bindText(4, albumTitle.isEmpty() ? none : albumTitle);
    statement.bindText(5, coverAddress.isEmpty() ? none : coverAddress);
    statement.bindInt64(6, when.toSecsSinceEpoch());
    if (const Result<void> ran = statement.run(); !ran) {
        return tx::rollbackWith(m_connection, ran.failure());
    }

    if (const Result<void> filled = fillInFoundDetails(m_connection); !filled) {
        return tx::rollbackWith(m_connection, filled.failure());
    }
    if (const Result<void> committed = m_connection.exec("COMMIT;"); !committed) {
        return tx::rollbackWith(m_connection, committed.failure());
    }
    return Result<void>::success();
}

void FoundDetailsRepository::fillIn(Track& track)
{
    const bool lacksCover = track.artworkUrl.isEmpty();
    const bool lacksAlbum = track.album.isEmpty() || track.album == QLatin1StringView("Unknown Album");
    if (track.isRemote() || (!lacksCover && !lacksAlbum)) {
        return;
    }
    Result<SqliteStatement> prepared = m_connection.prepare("SELECT ArtworkUrl, Album FROM Tracks WHERE SourceKey=?1;");
    if (!prepared) {
        return;
    }
    SqliteStatement& statement = prepared.value();
    statement.bindText(1, catalogSourceKey(track));
    if (!statement.step().valueOr(false)) {
        return;
    }
    if (lacksCover) {
        track.artworkUrl = statement.columnText(0);
    }
    if (const QString album = statement.columnText(1); lacksAlbum && !album.isEmpty()) {
        track.album = album;
    }
}

Result<void> fillInFoundDetails(SqliteConnection& connection)
{
    // Covers go twice: some are kept under the album name filled in between.
    const QByteArray sql = fillInCoversSql() + fillInAlbumsSql() + fillInCoversSql();
    return connection.exec(sql.constData());
}

} // namespace lmp::core::db
