#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"

#include <QByteArray>
#include <QDateTime>
#include <QFuture>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QThreadPool>
#include <QtGlobal>

#include <optional>

namespace lmp::core::melometa {

// What Home shows of the world's music, made anew each day. Every shelf's id
// is unique: the ones below, and "genre-<name>" for the genres.
struct DailyLists {
    static constexpr QLatin1StringView NewReleases{"new-releases"};
    static constexpr QLatin1StringView PopularArtists{"popular-artists"};
    static constexpr QLatin1StringView TopSongs{"top-songs"};

    catalog::Shelf newReleases;
    catalog::Shelf popularArtists;
    // Each artist's most listened-to song only.
    catalog::Shelf topSongs;
    QList<catalog::Shelf> genres;

    [[nodiscard]] std::optional<catalog::Shelf> shelf(const QString& id) const;
};

// Reads the file the lists come in:
//   {"format": 1,
//    "newReleases": [{"id", "title", "artist", "date", "kind", "coverRelease", "cover"}],
//    "artists": [{"id", "name"}],
//    "topSongs": [song],
//    "genres": [{"id": "hip-hop", "name": "Hip-hop", "songs": [song]}]}
//   song: {"id", "title", "artistId", "artist", "releaseId", "album", "coverRelease", "cover"}
// Ids are MusicBrainz ids (a release's is its release group); "cover" is a
// picture's Cover Art Archive number. An entry without an id or a title is
// left out; a file without any entry is a failure.
[[nodiscard]] Result<DailyLists> parseDailyLists(const QByteArray& payload);

// The lists on this PC. load() and the destructor are the GUI thread's; the
// file is read on this object's one worker thread, again only when it was
// replaced. Futures finish there: continue them with a context object.
class DailyListsStore {
public:
    static constexpr qint64 MaxFileBytes = 4LL * 1024 * 1024;

    explicit DailyListsStore(QString filePath);
    ~DailyListsStore();

    DailyListsStore(const DailyListsStore&) = delete;
    DailyListsStore& operator=(const DailyListsStore&) = delete;

    // NotFound while there is no file yet.
    [[nodiscard]] QFuture<Result<DailyLists>> load();

private:
    // Worker thread only.
    [[nodiscard]] Result<DailyLists> read();

    const QString m_filePath;
    // Both belong to the worker thread.
    std::optional<DailyLists> m_lists;
    QDateTime m_readVersion;
    // Last, so that its work is over before the lists go.
    QThreadPool m_worker;
};

} // namespace lmp::core::melometa
