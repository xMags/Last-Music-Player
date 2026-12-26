#pragma once

#include "core/async/Result.h"
#include "core/melometa/WordIndex.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QList>
#include <QString>
#include <QtGlobal>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace lmp::core::melometa {

// The names and MusicBrainz ids of one song, artist or album of the list.
// Ids are lower-case UUID text; an id the list does not know is empty.
struct ListedArtist {
    QString id;
    // As credited on the song: "Luis Fonsi feat. Daddy Yankee".
    QString name;
    int listeners = 0;
};

struct ListedAlbum {
    QString releaseId;
    QString title;
    QString artistId;
    QString artistName;
    QString coverUrl;
    int listeners = 0;
};

struct ListedSong {
    QString recordingId;
    QString title;
    // The first credited artist's id, and the whole credit.
    QString artistId;
    QString artistName;
    QString albumReleaseId;
    QString albumTitle;
    QString coverUrl;
    int listeners = 0;
    // How well a search found it (WordIndex::Match::quality); 1 elsewhere.
    double quality = 1;
};

// The most listened-to songs of the world, kept on this PC: found without
// asking anyone. Built once from its file, then only read: safe to use from
// several threads. Building takes a moment and belongs on a worker thread.
//
// The file is the SHA-256 of what follows it (32 bytes), then qCompress() of
// UTF-8 lines with tab-separated fields:
//   melometa-songs  1  <artists>  <albums>  <songs>
//   artist: <id>  <credit>  <1 when it credits one artist alone>
//   album:  <release id>  <cover id>  <title>
//   song:   <id>  <artist line>  <album line>  <listeners>  <title>
// Ids are the 16 bytes of the UUID in unpadded base64url. Lines are counted
// from 0 in their own section; -1 is none. Songs come most listened-to first.
class SongList {
public:
    // InvalidResponse when any part of the file is not as described.
    [[nodiscard]] static Result<SongList> read(const QByteArray& packed);

    [[nodiscard]] std::size_t size() const { return m_songs.size(); }

    [[nodiscard]] QList<ListedSong> findSongs(const QString& query, std::size_t limit) const;
    [[nodiscard]] QList<ListedArtist> findArtists(const QString& query, std::size_t limit) const;
    [[nodiscard]] QList<ListedAlbum> findAlbums(const QString& query, std::size_t limit) const;
    // The artist's most listened-to songs, best known first.
    [[nodiscard]] QList<ListedSong> songsBy(const QString& artistId, std::size_t limit) const;

    // The largest file and unpacked text accepted.
    static constexpr qint64 MaxPackedBytes = 32 * 1024 * 1024;
    static constexpr quint32 MaxTextBytes = 96 * 1024 * 1024;

private:
    static constexpr qint32 None = -1;

    // The list holds hundreds of thousands of ids and names. Each as a string
    // of its own took ten times the memory of the file's text, so ids are
    // kept as their bytes and names in one text (m_names).
    //
    // A UUID's bytes; all zero is none.
    using Id = std::array<char, 16>;
    // Where a name starts in m_names.
    using NameStart = quint32;

    struct Credit {
        Id id{};
        NameStart name = 0;
        bool alone = false;
    };
    struct Album {
        Id releaseId{};
        NameStart coverId = 0;
        NameStart title = 0;
    };
    struct Song {
        Id id{};
        NameStart title = 0;
        qint32 credit = None;
        qint32 album = None;
        qint32 listeners = 0;
    };
    // One entry of m_artists or m_albums: the line that names it and the
    // listeners of all its songs together.
    struct Named {
        qint32 line = None;
        // For albums: the credit of its best known song.
        qint32 credit = None;
        int listeners = 0;
    };
    class Reader;

    [[nodiscard]] static std::optional<Id> readId(QByteArrayView text);
    [[nodiscard]] static QString idText(const Id& id);

    [[nodiscard]] NameStart keepName(QByteArrayView name);
    [[nodiscard]] QString nameAt(NameStart start) const;

    void buildIndexes();
    void collectArtistsAndAlbums();
    void orderSongsByArtist();

    // Null for None.
    [[nodiscard]] const Credit* creditAt(qint32 line) const;
    [[nodiscard]] const Album* albumAt(qint32 line) const;
    [[nodiscard]] QString creditName(qint32 line) const;
    // The artist of a song in m_songsByArtist.
    [[nodiscard]] const Id& artistOf(quint32 song) const;
    [[nodiscard]] ListedSong listed(const Song& song) const;

    // Every name as UTF-8, each ended by a line break, which no name holds.
    QByteArray m_names;

    std::vector<Credit> m_credits;
    std::vector<Album> m_albumLines;
    std::vector<Song> m_songs;
    std::vector<Named> m_artists;
    std::vector<Named> m_albums;
    // Positions in m_songs of the songs with an artist, by the artist's id
    // and then in list order.
    std::vector<quint32> m_songsByArtist;
    WordIndex m_songIndex;
    WordIndex m_artistIndex;
    WordIndex m_albumIndex;
};

} // namespace lmp::core::melometa
