#include "core/melometa/MelometaAlbums.h"

#include "core/catalog/CatalogModels.h"
#include "core/library/SameSong.h"
#include "core/melometa/MelometaIds.h"
#include "core/melometa/MelometaItems.h"
#include "core/melometa/MelometaParser.h"
#include "core/melometa/SongListStore.h"
#include "core/model/DisplayTitle.h"
#include "core/model/Track.h"
#include "core/net/HttpMessage.h"

#include <QList>
#include <QRegularExpression>
#include <QSet>
#include <QString>

#include <algorithm>
#include <optional>

namespace lmp::core::melometa {

namespace {

using catalog::ReleaseKind;

[[nodiscard]] QFuture<MelometaAlbums::Outcome> ready(const MelometaAlbums::Outcome& outcome)
{
    return QtFuture::makeReadyValueFuture(outcome);
}

[[nodiscard]] Failure notCertain()
{
    return Failure::of(FailureKind::NotFound, QStringLiteral("No album is certainly this one."));
}

// The album's name without the notes that tell its editions apart. A note that
// names another recording ("Taylor's Version", "Live") stays.
[[nodiscard]] QString withoutEditionNotes(const QString& album)
{
    static const QString notes = QStringLiteral(
        R"((?:deluxe|expanded|remaster(?:ed)?|anniversary|bonus|explicit|(?:special|limited|collector.?s|platinum|standard|international)\s+edition))");
    static const QRegularExpression bracketed(QStringLiteral(R"(\s*[[(][^\])]*\b)") + notes
                                                  + QStringLiteral(R"(\b[^\])]*[\])])"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression trailing(
        QStringLiteral(R"(\s+[-\x{2013}]\s+(?:ep|single|(?:\d{4}\s+)?remaster(?:ed)?(?:\s+\d{4})?)$)"),
        QRegularExpression::CaseInsensitiveOption);
    QString bare = displayAlbumTitle(album);
    bare.remove(bracketed);
    bare.remove(trailing);
    return bare.trimmed();
}

[[nodiscard]] bool isSameAlbumName(const QString& a, const QString& b)
{
    const QString name = comparableText(withoutEditionNotes(a));
    return !name.isEmpty() && name == comparableText(withoutEditionNotes(b));
}

// Everyone credited in "A, B feat. C", and the credit as a whole.
[[nodiscard]] QSet<QString> creditedArtists(const QString& credit)
{
    static const QRegularExpression separator(
        QStringLiteral(R"(\s*[,&;()\[\]]\s*|\s+(?:feat|ft|featuring|with|and|x)\b\.?\s*)"),
        QRegularExpression::CaseInsensitiveOption);
    QSet<QString> artists{comparableText(credit)};
    for (const QString& artist : credit.split(separator, Qt::SkipEmptyParts)) {
        artists.insert(comparableText(artist));
    }
    artists.remove(QString());
    return artists;
}

[[nodiscard]] bool sharesAnArtist(const QString& a, const QString& b)
{
    return creditedArtists(a).intersects(creditedArtists(b));
}

[[nodiscard]] bool isWantedSong(const AlbumLookup& wanted, const Track& song)
{
    return sharesAnArtist(wanted.artist, song.artist)
        && sameSongKeys(songKey(displayTitle(wanted.title), wanted.artist),
                        songKey(displayTitle(song.title), song.artist));
}

// The album of the wanted song: the one the file names, or for a file that
// names none the one the song is best known from.
[[nodiscard]] std::optional<FoundAlbum> albumAmongSongs(const AlbumLookup& wanted, const QList<Track>& songs)
{
    for (const Track& song : songs) {
        const bool rightAlbum = wanted.album.isEmpty() ? !song.album.isEmpty()
                                                       : isSameAlbumName(wanted.album, song.album);
        if (rightAlbum && isWantedSong(wanted, song)) {
            return FoundAlbum{.title = song.album, .coverUrl = song.artworkUrl};
        }
    }
    return std::nullopt;
}

// As albumAmongSongs, for an online search: it lists a song once for each album
// it is on, in no useful order. Without a name to go by, they have to agree.
[[nodiscard]] std::optional<FoundAlbum> agreedAlbumAmongSongs(const AlbumLookup& wanted, const QList<Track>& songs)
{
    const std::optional<FoundAlbum> found = albumAmongSongs(wanted, songs);
    if (!found || !wanted.album.isEmpty()) {
        return found;
    }
    const bool onAnotherAlbum = std::any_of(songs.cbegin(), songs.cend(), [&](const Track& song) {
        return !song.album.isEmpty() && !isSameAlbumName(found->title, song.album) && isWantedSong(wanted, song);
    });
    return onAnotherAlbum ? std::nullopt : found;
}

[[nodiscard]] std::optional<FoundAlbum> albumInList(const AlbumLookup& wanted, const ListFindings& findings)
{
    if (wanted.album.isEmpty()) {
        QList<Track> songs;
        for (const ListedSong& song : findings.songs) {
            songs.append(trackOf(song));
        }
        return albumAmongSongs(wanted, songs);
    }
    for (const ListedAlbum& album : findings.albums) {
        if (!album.coverUrl.isEmpty() && isSameAlbumName(wanted.album, album.title)
            && sharesAnArtist(wanted.artist, album.artistName)) {
            return FoundAlbum{.title = album.title, .coverUrl = album.coverUrl};
        }
    }
    return std::nullopt;
}

// A single often shares its name with the album it is from.
[[nodiscard]] ReleaseKind wantedKind(const QString& album)
{
    if (album.endsWith(QLatin1StringView(" - Single"), Qt::CaseInsensitive)) {
        return ReleaseKind::Single;
    }
    if (album.endsWith(QLatin1StringView(" EP"), Qt::CaseInsensitive)) {
        return ReleaseKind::Ep;
    }
    return ReleaseKind::None;
}

[[nodiscard]] std::optional<FoundAlbum> albumAmongReleases(const AlbumLookup& wanted,
                                                           const QList<ReleaseGroup>& releases)
{
    const ReleaseGroup* found = nullptr;
    for (const ReleaseGroup& release : releases) {
        if (!isSameAlbumName(wanted.album, release.title) || !sharesAnArtist(wanted.artist, release.artistName)) {
            continue;
        }
        if (release.kind == wantedKind(wanted.album)) {
            found = &release;
            break;
        }
        if (found == nullptr) {
            found = &release;
        }
    }
    if (found == nullptr) {
        return std::nullopt;
    }
    return FoundAlbum{.title = found->title, .coverUrl = releaseGroupCoverUrl(found->id)};
}

} // namespace

MelometaAlbums::MelometaAlbums(SongListStore& list, MelometaClient& client, QObject* parent)
    : QObject(parent)
    , m_list(list)
    , m_client(client)
{
}

QFuture<MelometaAlbums::Outcome> MelometaAlbums::find(const AlbumLookup& wanted)
{
    const bool byAlbum = !wanted.album.isEmpty();
    const QString name = byAlbum ? withoutEditionNotes(wanted.album) : displayTitle(wanted.title);
    return m_list.find(firstCreditedArtist(wanted.artist) + QLatin1Char(' ') + name)
        .then(this,
              [this, wanted, byAlbum](const ListFindings& findings) -> QFuture<Outcome> {
                  if (const std::optional<FoundAlbum> listed = albumInList(wanted, findings)) {
                      return ready(*listed);
                  }
                  return byAlbum ? searchAlbums(wanted) : searchSongs(wanted);
              })
        .unwrap();
}

QFuture<MelometaAlbums::Outcome> MelometaAlbums::searchAlbums(const AlbumLookup& wanted)
{
    return m_client.findAlbum(withoutEditionNotes(wanted.album), firstCreditedArtist(wanted.artist))
        .then(this,
              [this, wanted](const Result<net::HttpResponse>& answer) -> QFuture<Outcome> {
                  if (!answer) {
                      return ready(answer.failure());
                  }
                  const Result<QList<ReleaseGroup>> releases = parseAlbumSearch(answer.value().body);
                  if (!releases) {
                      return ready(releases.failure());
                  }
                  if (const std::optional<FoundAlbum> found = albumAmongReleases(wanted, releases.value())) {
                      return ready(*found);
                  }
                  // An album credited to others, such as a film's: one of its
                  // songs leads there.
                  return searchSongs(wanted);
              })
        .unwrap();
}

QFuture<MelometaAlbums::Outcome> MelometaAlbums::searchSongs(const AlbumLookup& wanted)
{
    return m_client.searchSongs(firstCreditedArtist(wanted.artist) + QLatin1Char(' ') + displayTitle(wanted.title))
        .then(this, [wanted](const Result<net::HttpResponse>& answer) -> Outcome {
            if (!answer) {
                return answer.failure();
            }
            const Result<QList<Track>> songs = parseSongSearch(answer.value().body);
            if (!songs) {
                return songs.failure();
            }
            const std::optional<FoundAlbum> found = agreedAlbumAmongSongs(wanted, songs.value());
            return found ? Outcome(*found) : Outcome(notCertain());
        });
}

} // namespace lmp::core::melometa
