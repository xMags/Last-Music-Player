#pragma once

#include "core/async/Result.h"
#include "core/db/Database.h"
#include "core/library/AlbumLookup.h"
#include "core/model/Track.h"

#include <QDateTime>
#include <QList>
#include <QString>

namespace lmp::core::db {

// The covers and album names found online for music files that lack them (the
// FoundDetails table), and the library rows they are shown in. Only what a
// file leaves out is filled in; nothing it does say is ever replaced.
//
// Kept by what the files say, not by file: a file tagged anew no longer
// matches what was found for its old tags.
//
// Not thread-safe. It works on the database's connection and belongs to the
// database's owner thread; that Database must outlive it.
class FoundDetailsRepository {
public:
    explicit FoundDetailsRepository(Database& database);

    // What to look up for the files of the last folder scan, the newest files
    // first: once per album, or per song that names none. Files without an
    // artist, and what was looked up after `doneSince`, are left out.
    [[nodiscard]] QList<AlbumLookup> incomplete(const QDateTime& doneSince);

    // Remembers the outcome of a lookup and shows it in the library.
    // `coverAddress` is the picture on this PC. Both are empty when nothing
    // was found.
    [[nodiscard]] Result<void> save(const AlbumLookup& lookup, const QString& albumTitle, const QString& coverAddress,
                                    const QDateTime& when);

    // Gives a music file's song read earlier the cover and album name the
    // library shows for it now, where the song lacks them.
    void fillIn(Track& track);

private:
    SqliteConnection& m_connection;
};

// Fills in what earlier lookups found, after a scan wrote the files' own tags
// again. Belongs in the caller's transaction.
[[nodiscard]] Result<void> fillInFoundDetails(SqliteConnection& connection);

} // namespace lmp::core::db
