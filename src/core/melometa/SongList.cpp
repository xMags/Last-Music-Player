#include "core/melometa/SongList.h"

#include "core/melometa/MelometaIds.h"

#include <QByteArrayView>
#include <QCryptographicHash>
#include <QUuid>
#include <QtEndian>

#include <algorithm>
#include <limits>
#include <optional>
#include <utility>

namespace lmp::core::melometa {

namespace {

constexpr QByteArrayView kSignature{"melometa-songs"};
constexpr QByteArrayView kVersion{"1"};
constexpr qsizetype kIdBytes = 16;
constexpr qsizetype kChecksumBytes = 32;
// qCompress starts its data with the unpacked size, big-endian.
constexpr qsizetype kSizeBytes = 4;

[[nodiscard]] Failure damaged(const QString& detail)
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("song list: ") + detail);
}

// "" stays "": not every line has an id. Nothing when it is not an id.
[[nodiscard]] std::optional<QByteArray> idBytes(QByteArrayView text)
{
    if (text.isEmpty()) {
        return QByteArray();
    }
    const auto decoded = QByteArray::fromBase64Encoding(
        text.toByteArray(), QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || decoded.decoded.size() != kIdBytes) {
        return std::nullopt;
    }
    return decoded.decoded;
}

[[nodiscard]] QString idText(const QByteArray& bytes)
{
    return bytes.isEmpty() ? QString() : QUuid::fromRfc4122(bytes).toString(QUuid::WithoutBraces);
}

} // namespace

// Reads the lines of the unpacked file in order.
class SongList::Reader {
public:
    explicit Reader(const QByteArray& text)
        : m_rest(text)
    {
    }

    // The next line's fields; false when there is no line or it does not
    // have exactly `count` fields.
    [[nodiscard]] bool next(qsizetype count)
    {
        if (m_rest.isEmpty()) {
            return false;
        }
        const qsizetype end = m_rest.indexOf('\n');
        QByteArrayView line = end < 0 ? m_rest : m_rest.first(end);
        m_rest = end < 0 ? QByteArrayView() : m_rest.sliced(end + 1);

        m_fields.clear();
        for (qsizetype tab = line.indexOf('\t'); tab >= 0; tab = line.indexOf('\t')) {
            m_fields.push_back(line.first(tab));
            line = line.sliced(tab + 1);
        }
        m_fields.push_back(line);
        return static_cast<qsizetype>(m_fields.size()) == count;
    }

    [[nodiscard]] QByteArrayView field(std::size_t at) const { return m_fields[at]; }
    [[nodiscard]] QString text(std::size_t at) const { return QString::fromUtf8(m_fields[at]); }

    // A whole number from `lowest` up to, not including, `end`.
    [[nodiscard]] std::optional<qint32> number(std::size_t at, qint32 lowest, qint64 end) const
    {
        bool ok = false;
        const int value = m_fields[at].toInt(&ok);
        return ok && value >= lowest && value < end ? std::optional<qint32>(value) : std::nullopt;
    }

private:
    QByteArrayView m_rest;
    std::vector<QByteArrayView> m_fields;
};

Result<SongList> SongList::read(const QByteArray& packed)
{
    if (packed.size() <= kChecksumBytes + kSizeBytes || packed.size() > MaxPackedBytes) {
        return damaged(QStringLiteral("size out of range"));
    }
    // Checked before unpacking: qUncompress aborts on data that is cut short.
    const QByteArrayView data = QByteArrayView(packed).sliced(kChecksumBytes);
    if (QCryptographicHash::hash(data, QCryptographicHash::Sha256) != packed.first(kChecksumBytes)) {
        return damaged(QStringLiteral("checksum does not match"));
    }
    if (qFromBigEndian<quint32>(data.data()) > MaxTextBytes) {
        return damaged(QStringLiteral("unpacked size out of range"));
    }
    const QByteArray text = qUncompress(reinterpret_cast<const uchar*>(data.data()), data.size());
    if (text.isEmpty()) {
        return damaged(QStringLiteral("cannot be unpacked"));
    }

    constexpr qint64 mostLines = 2'000'000;
    Reader reader(text);
    if (!reader.next(5) || reader.field(0) != kSignature || reader.field(1) != kVersion) {
        return damaged(QStringLiteral("unknown kind or version"));
    }
    const std::optional<qint32> credits = reader.number(2, 0, mostLines);
    const std::optional<qint32> albums = reader.number(3, 0, mostLines);
    const std::optional<qint32> songs = reader.number(4, 1, mostLines);
    if (!credits || !albums || !songs) {
        return damaged(QStringLiteral("counts out of range"));
    }

    SongList list;
    for (qint32 line = 0; line < *credits; ++line) {
        const std::optional<QByteArray> id = reader.next(3) ? idBytes(reader.field(0)) : std::nullopt;
        if (!id) {
            return damaged(QStringLiteral("artist line %1").arg(line));
        }
        list.m_credits.push_back({*id, reader.text(1), reader.field(2) == QByteArrayView("1")});
    }
    for (qint32 line = 0; line < *albums; ++line) {
        const std::optional<QByteArray> id = reader.next(3) ? idBytes(reader.field(0)) : std::nullopt;
        if (!id) {
            return damaged(QStringLiteral("album line %1").arg(line));
        }
        list.m_albumLines.push_back({*id, reader.text(1), reader.text(2)});
    }
    for (qint32 line = 0; line < *songs; ++line) {
        const std::optional<QByteArray> id = reader.next(5) ? idBytes(reader.field(0)) : std::nullopt;
        if (!id || id->isEmpty()) {
            return damaged(QStringLiteral("song line %1").arg(line));
        }
        const std::optional<qint32> credit = reader.number(1, None, *credits);
        const std::optional<qint32> album = reader.number(2, None, *albums);
        const std::optional<qint32> listeners = reader.number(3, 0, std::numeric_limits<qint32>::max());
        if (!credit || !album || !listeners) {
            return damaged(QStringLiteral("song line %1").arg(line));
        }
        list.m_songs.push_back({*id, reader.text(4), *credit, *album, *listeners});
    }
    list.buildIndexes();
    return list;
}

void SongList::buildIndexes()
{
    QHash<QByteArray, std::size_t> artistById;
    QHash<qint32, std::size_t> albumByLine;
    std::vector<WordIndex::Entry> songEntries;
    songEntries.reserve(m_songs.size());

    for (std::size_t at = 0; at < m_songs.size(); ++at) {
        const Song& song = m_songs[at];
        const Credit* credit = song.credit == None ? nullptr : &m_credits[static_cast<std::size_t>(song.credit)];
        songEntries.push_back({searchWords(song.title), searchWords(credit ? credit->name : QString()), song.listeners});

        if (credit != nullptr && !credit->id.isEmpty()) {
            m_songsByArtist[credit->id].push_back(static_cast<quint32>(at));
            // Named by a credit of their own, not by "A feat. B".
            const auto known = artistById.constFind(credit->id);
            if (known != artistById.constEnd()) {
                m_artists[*known].listeners += song.listeners;
            } else if (credit->alone) {
                artistById.insert(credit->id, m_artists.size());
                m_artists.push_back({song.credit, None, song.listeners});
            }
        }
        if (song.album != None) {
            const auto known = albumByLine.constFind(song.album);
            if (known != albumByLine.constEnd()) {
                m_albums[*known].listeners += song.listeners;
            } else {
                albumByLine.insert(song.album, m_albums.size());
                m_albums.push_back({song.album, song.credit, song.listeners});
            }
        }
    }
    m_songIndex = WordIndex(songEntries);

    std::vector<WordIndex::Entry> artistEntries;
    artistEntries.reserve(m_artists.size());
    for (const Named& artist : m_artists) {
        artistEntries.push_back(
            {searchWords(m_credits[static_cast<std::size_t>(artist.line)].name), {}, artist.listeners});
    }
    m_artistIndex = WordIndex(artistEntries);

    std::vector<WordIndex::Entry> albumEntries;
    albumEntries.reserve(m_albums.size());
    for (const Named& album : m_albums) {
        const QString maker = album.credit == None ? QString() : m_credits[static_cast<std::size_t>(album.credit)].name;
        albumEntries.push_back({searchWords(m_albumLines[static_cast<std::size_t>(album.line)].title),
                                searchWords(maker), album.listeners});
    }
    m_albumIndex = WordIndex(albumEntries);
}

QList<ListedSong> SongList::findSongs(const QString& query, std::size_t limit) const
{
    QList<ListedSong> found;
    for (const WordIndex::Match& match : m_songIndex.search(query, limit)) {
        ListedSong song = listed(m_songs[match.entry]);
        song.quality = match.quality;
        found.append(std::move(song));
    }
    return found;
}

QList<ListedArtist> SongList::findArtists(const QString& query, std::size_t limit) const
{
    QList<ListedArtist> found;
    for (const WordIndex::Match& match : m_artistIndex.search(query, limit)) {
        const Named& artist = m_artists[match.entry];
        const Credit& credit = m_credits[static_cast<std::size_t>(artist.line)];
        found.append({idText(credit.id), credit.name, artist.listeners});
    }
    return found;
}

QList<ListedAlbum> SongList::findAlbums(const QString& query, std::size_t limit) const
{
    QList<ListedAlbum> found;
    for (const WordIndex::Match& match : m_albumIndex.search(query, limit)) {
        const Named& entry = m_albums[match.entry];
        const Album& album = m_albumLines[static_cast<std::size_t>(entry.line)];
        const QString releaseId = idText(album.releaseId);
        const Credit maker = entry.credit == None ? Credit{} : m_credits[static_cast<std::size_t>(entry.credit)];
        found.append({releaseId, album.title, idText(maker.id), maker.name, releaseCoverUrl(releaseId, album.coverId),
                      entry.listeners});
    }
    return found;
}

QList<ListedSong> SongList::songsBy(const QString& artistId, std::size_t limit) const
{
    QList<ListedSong> songs;
    const auto found = m_songsByArtist.constFind(QUuid::fromString(artistId).toRfc4122());
    if (found == m_songsByArtist.constEnd()) {
        return songs;
    }
    for (std::size_t at = 0; at < std::min(limit, found->size()); ++at) {
        songs.append(listed(m_songs[(*found)[at]]));
    }
    return songs;
}

ListedSong SongList::listed(const Song& song) const
{
    ListedSong result;
    result.recordingId = idText(song.id);
    result.title = song.title;
    result.listeners = song.listeners;
    if (song.credit != None) {
        const Credit& credit = m_credits[static_cast<std::size_t>(song.credit)];
        result.artistId = idText(credit.id);
        result.artistName = credit.name;
    }
    if (song.album != None) {
        const Album& album = m_albumLines[static_cast<std::size_t>(song.album)];
        result.albumReleaseId = idText(album.releaseId);
        result.albumTitle = album.title;
        result.coverUrl = releaseCoverUrl(result.albumReleaseId, album.coverId);
    }
    return result;
}

} // namespace lmp::core::melometa
