#pragma once

#include "core/melometa/SongList.h"

#include <QDateTime>
#include <QFuture>
#include <QList>
#include <QString>
#include <QStringList>
#include <QThreadPool>

#include <optional>

namespace lmp::core::melometa {

// What the song list has for a search, best first.
struct ListFindings {
    QList<ListedSong> songs;
    QList<ListedArtist> artists;
    QList<ListedAlbum> albums;
};

// The song list file on this PC, searched away from the GUI thread. The file
// is read when it is first needed and again after it was replaced; without a
// readable file every answer is empty.
//
// Threading: calls come from the GUI thread; the work runs on this object's
// one worker thread, in the order asked, and futures finish there (continue
// them with a context object). The destructor waits for work still running.
class SongListStore {
public:
    static constexpr std::size_t SongLimit = 30;
    static constexpr std::size_t ArtistLimit = 8;
    static constexpr std::size_t AlbumLimit = 12;

    explicit SongListStore(QString filePath);
    ~SongListStore();

    SongListStore(const SongListStore&) = delete;
    SongListStore& operator=(const SongListStore&) = delete;

    [[nodiscard]] QFuture<ListFindings> find(const QString& query);
    // The artist's most listened-to songs, best known first.
    [[nodiscard]] QFuture<QList<ListedSong>> songsBy(const QString& artistId, std::size_t limit);
    // The most listened-to song of each of these artists, in their order;
    // artists without one are left out.
    [[nodiscard]] QFuture<QList<ListedSong>> bestSongs(const QStringList& artistIds);
    // Reads the file ahead of the first search.
    void warmUp();
    // Frees the list; the next use reads it again.
    void release();

private:
    // Worker thread only: the list, read when it has to be. Null without one.
    [[nodiscard]] const SongList* list();

    const QString m_filePath;
    // Both belong to the worker thread.
    std::optional<SongList> m_list;
    QDateTime m_readVersion;
    // Last, so that it is gone (and its work with it) before the list is.
    QThreadPool m_worker;
};

} // namespace lmp::core::melometa
