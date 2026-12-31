#pragma once

#include "core/model/Track.h"

#include <QList>
#include <QString>
#include <QtGlobal>

namespace lmp::core::db {

// What a page of the songs list asks for. The defaults are those of earlier
// versions.
struct TrackQuery {
    // "All", "History", "Most", "Fav" or "Liked" (compared without regard to case).
    QString filter = QStringLiteral("All");
    // "DateAdded", "Title", "Artist", "Duration", "MostPlayed", "Album", "Genre"
    // or "Liked" (compared without regard to case). A playlist or album
    // collection knows the first four; another sort keeps its stored order.
    QString sort = QStringLiteral("DateAdded");
    // The sort the other way round. Not for playlists and album collections.
    bool reversed = false;
    // "All", "Account", "OnThisPc", "Downloads" (songs the player saved here) or
    // "OwnFiles" (all but those). Compared exactly.
    QString scope = QStringLiteral("All");
    // Empty, "album", "artist", "genre", "album-collection" or "playlist".
    QString groupKind;
    QString groupKey;
    // Optional case-insensitive substring match across title, artist and
    // album. LIKE wildcards are escaped here, so callers pass the listener's
    // text unchanged rather than building SQL patterns.
    QString searchText;
    // searchText may also match the genre. Not for playlists and album collections.
    bool searchGenre = false;
    // Fills playCount and lastPlayedAt too. Not for playlists and album collections.
    bool withPlays = false;
    // The signed-in account, needed for an account playlist.
    QString accountOwnerId;
    bool includeRemote = true;
    bool activeOnly = true;
    // Only the songs added last, this many, whatever the search and the sort; 0 means
    // all. Not for playlists and album collections.
    int newest = 0;
    int offset = 0;
    // 0 means every row.
    int limit = 0;

    [[nodiscard]] bool operator==(const TrackQuery&) const = default;
};

struct TrackPage {
    QList<Track> tracks;
    // Every match, not only this page.
    int totalCount = 0;
    double totalSeconds = 0.0;
};

struct LibraryStats {
    int songCount = 0;
    int albumCount = 0;
    int artistCount = 0;
    int genreCount = 0;
    double totalSeconds = 0.0;
};

// A song's play statistics, for exporting and merging them.
struct PlaybackStat {
    Track track;
    QString sourceKey;
    quint32 playCount = 0;
    quint64 lastPlayedOrder = 0;
};

// A remote song played in an older build that the account history can import.
struct HistoryImportCandidate {
    Track track;
    QString sourceKey;
    QString lastPlayedUtc;
};

} // namespace lmp::core::db
