#include "core/melometa/SongList.h"

#include "core/melometa/MelometaIds.h"

#include <QByteArrayView>
#include <QCryptographicHash>
#include <QHash>
#include <QUuid>
#include <QtEndian>

#include <algorithm>
#include <iterator>
#include <limits>
#include <optional>
#include <ranges>
#include <utility>

namespace lmp::core::melometa {

namespace {

constexpr QByteArrayView kSignature{"melometa-songs"};
constexpr QByteArrayView kVersion{"1"};
constexpr qsizetype kChecksumBytes = 32;
// qCompress starts its data with the unpacked size, big-endian.
constexpr qsizetype kSizeBytes = 4;
constexpr char kNameEnd = '\n';

[[nodiscard]] Failure damaged(const QString& detail)
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("song list: ") + detail);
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
    list.m_names.reserve(text.size());
    list.m_credits.reserve(static_cast<std::size_t>(*credits));
    for (qint32 line = 0; line < *credits; ++line) {
        const std::optional<Id> id = reader.next(3) ? readId(reader.field(0)) : std::nullopt;
        if (!id) {
            return damaged(QStringLiteral("artist line %1").arg(line));
        }
        list.m_credits.push_back({*id, list.keepName(reader.field(1)), reader.field(2) == QByteArrayView("1")});
    }
    list.m_albumLines.reserve(static_cast<std::size_t>(*albums));
    for (qint32 line = 0; line < *albums; ++line) {
        const std::optional<Id> id = reader.next(3) ? readId(reader.field(0)) : std::nullopt;
        if (!id) {
            return damaged(QStringLiteral("album line %1").arg(line));
        }
        list.m_albumLines.push_back({*id, list.keepName(reader.field(1)), list.keepName(reader.field(2))});
    }
    list.m_songs.reserve(static_cast<std::size_t>(*songs));
    for (qint32 line = 0; line < *songs; ++line) {
        const std::optional<Id> id = reader.next(5) ? readId(reader.field(0)) : std::nullopt;
        if (!id || *id == Id{}) {
            return damaged(QStringLiteral("song line %1").arg(line));
        }
        const std::optional<qint32> credit = reader.number(1, None, *credits);
        const std::optional<qint32> album = reader.number(2, None, *albums);
        const std::optional<qint32> listeners = reader.number(3, 0, std::numeric_limits<qint32>::max());
        if (!credit || !album || !listeners) {
            return damaged(QStringLiteral("song line %1").arg(line));
        }
        list.m_songs.push_back({*id, list.keepName(reader.field(4)), *credit, *album, *listeners});
    }
    list.m_names.squeeze();
    list.buildIndexes();
    return list;
}

// "" is none: not every line has an id. Nothing when it is not an id.
std::optional<SongList::Id> SongList::readId(QByteArrayView text)
{
    Id id{};
    if (text.isEmpty()) {
        return id;
    }
    const auto decoded = QByteArray::fromBase64Encoding(
        text.toByteArray(), QByteArray::Base64UrlEncoding | QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || decoded.decoded.size() != static_cast<qsizetype>(id.size())) {
        return std::nullopt;
    }
    std::ranges::copy(decoded.decoded, id.begin());
    return id;
}

QString SongList::idText(const Id& id)
{
    if (id == Id{}) {
        return {};
    }
    return QUuid::fromRfc4122(QByteArrayView(id.data(), std::ssize(id))).toString(QUuid::WithoutBraces);
}

SongList::NameStart SongList::keepName(QByteArrayView name)
{
    const NameStart start = static_cast<NameStart>(m_names.size());
    m_names.append(name).append(kNameEnd);
    return start;
}

QString SongList::nameAt(NameStart start) const
{
    const QByteArrayView rest = QByteArrayView(m_names).sliced(start);
    return QString::fromUtf8(rest.first(rest.indexOf(kNameEnd)));
}

void SongList::buildIndexes()
{
    collectArtistsAndAlbums();
    orderSongsByArtist();

    m_songIndex = WordIndex(m_songs.size(), [this](std::size_t at) {
        const Song& song = m_songs[at];
        return WordIndex::Entry{searchWords(nameAt(song.title)), searchWords(creditName(song.credit)), song.listeners};
    });
    m_artistIndex = WordIndex(m_artists.size(), [this](std::size_t at) {
        const Named& artist = m_artists[at];
        return WordIndex::Entry{searchWords(creditName(artist.line)), {}, artist.listeners};
    });
    m_albumIndex = WordIndex(m_albums.size(), [this](std::size_t at) {
        const Named& album = m_albums[at];
        return WordIndex::Entry{searchWords(nameAt(albumAt(album.line)->title)), searchWords(creditName(album.credit)),
                                album.listeners};
    });
}

void SongList::collectArtistsAndAlbums()
{
    QHash<QByteArrayView, std::size_t> artistById;
    QHash<qint32, std::size_t> albumByLine;
    for (const Song& song : m_songs) {
        if (const Credit* credit = creditAt(song.credit); credit != nullptr && credit->id != Id{}) {
            const QByteArrayView id(credit->id.data(), std::ssize(credit->id));
            // Named by a credit of their own, not by "A feat. B".
            if (const auto known = artistById.constFind(id); known != artistById.constEnd()) {
                m_artists[*known].listeners += song.listeners;
            } else if (credit->alone) {
                artistById.insert(id, m_artists.size());
                m_artists.push_back({song.credit, None, song.listeners});
            }
        }
        if (song.album == None) {
            continue;
        }
        if (const auto known = albumByLine.constFind(song.album); known != albumByLine.constEnd()) {
            m_albums[*known].listeners += song.listeners;
        } else {
            albumByLine.insert(song.album, m_albums.size());
            m_albums.push_back({song.album, song.credit, song.listeners});
        }
    }
}

void SongList::orderSongsByArtist()
{
    m_songsByArtist.reserve(m_songs.size());
    for (std::size_t at = 0; at < m_songs.size(); ++at) {
        const Credit* credit = creditAt(m_songs[at].credit);
        if (credit != nullptr && credit->id != Id{}) {
            m_songsByArtist.push_back(static_cast<quint32>(at));
        }
    }
    std::ranges::stable_sort(m_songsByArtist, {}, [this](quint32 song) { return artistOf(song); });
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
        found.append({idText(creditAt(artist.line)->id), creditName(artist.line), artist.listeners});
    }
    return found;
}

QList<ListedAlbum> SongList::findAlbums(const QString& query, std::size_t limit) const
{
    QList<ListedAlbum> found;
    for (const WordIndex::Match& match : m_albumIndex.search(query, limit)) {
        const Named& entry = m_albums[match.entry];
        const Album* album = albumAt(entry.line);
        const Credit* maker = creditAt(entry.credit);
        const QString releaseId = idText(album->releaseId);
        found.append({releaseId, nameAt(album->title), maker ? idText(maker->id) : QString(), creditName(entry.credit),
                      releaseCoverUrl(releaseId, nameAt(album->coverId)), entry.listeners});
    }
    return found;
}

QList<ListedSong> SongList::songsBy(const QString& artistId, std::size_t limit) const
{
    Id wanted{};
    std::ranges::copy(QUuid::fromString(artistId).toRfc4122(), wanted.begin());
    const auto theirs = std::ranges::equal_range(m_songsByArtist, wanted, {},
                                                 [this](quint32 song) { return artistOf(song); });
    QList<ListedSong> songs;
    for (const quint32 at : theirs | std::views::take(limit)) {
        songs.append(listed(m_songs[at]));
    }
    return songs;
}

const SongList::Credit* SongList::creditAt(qint32 line) const
{
    return line == None ? nullptr : &m_credits[static_cast<std::size_t>(line)];
}

const SongList::Album* SongList::albumAt(qint32 line) const
{
    return line == None ? nullptr : &m_albumLines[static_cast<std::size_t>(line)];
}

QString SongList::creditName(qint32 line) const
{
    const Credit* credit = creditAt(line);
    return credit == nullptr ? QString() : nameAt(credit->name);
}

const SongList::Id& SongList::artistOf(quint32 song) const
{
    return creditAt(m_songs[song].credit)->id;
}

ListedSong SongList::listed(const Song& song) const
{
    ListedSong result;
    result.recordingId = idText(song.id);
    result.title = nameAt(song.title);
    result.listeners = song.listeners;
    if (const Credit* credit = creditAt(song.credit)) {
        result.artistId = idText(credit->id);
        result.artistName = nameAt(credit->name);
    }
    if (const Album* album = albumAt(song.album)) {
        result.albumReleaseId = idText(album->releaseId);
        result.albumTitle = nameAt(album->title);
        result.coverUrl = releaseCoverUrl(result.albumReleaseId, nameAt(album->coverId));
    }
    return result;
}

} // namespace lmp::core::melometa
