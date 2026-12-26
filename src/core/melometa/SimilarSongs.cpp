#include "core/melometa/SimilarSongs.h"

#include "core/melometa/MelometaItems.h"
#include "core/melometa/MelometaParser.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>

#include <algorithm>
#include <utility>

namespace lmp::core::melometa {

namespace {

// The artist a song is filed under: without its guests.
[[nodiscard]] QString mainArtist(const Track& track)
{
    static const QRegularExpression guests(QStringLiteral("(;|\\s[\\(\\[]?(feat|ft|featuring)\\b).*$"),
                                           QRegularExpression::CaseInsensitiveOption);
    const QString known = track.primaryArtistName.trimmed();
    return known.isEmpty() ? QString(track.artist).remove(guests).trimmed() : known;
}

// The artists of `songs`, those with most songs first; equal ones in the
// songs' own order.
[[nodiscard]] QStringList artistsByCount(const QList<Track>& songs)
{
    QHash<QString, int> counts;
    QStringList artists;
    for (const Track& song : songs) {
        const QString artist = mainArtist(song);
        if (!artist.isEmpty() && ++counts[artist.toCaseFolded()] == 1) {
            artists.append(artist);
        }
    }
    std::stable_sort(artists.begin(), artists.end(), [&counts](const QString& left, const QString& right) {
        return counts.value(left.toCaseFolded()) > counts.value(right.toCaseFolded());
    });
    return artists;
}

} // namespace

QStringList favouriteArtists(const QList<Track>& liked, const QList<Track>& played)
{
    QStringList favourites = artistsByCount(liked);
    for (const QString& artist : artistsByCount(played)) {
        if (!favourites.contains(artist, Qt::CaseInsensitive)) {
            favourites.append(artist);
        }
    }
    return favourites.mid(0, SimilarSongs::MostAsked);
}

SimilarSongs::SimilarSongs(SongListStore& list, MelometaClient& client, QObject* parent)
    : QObject(parent)
    , m_list(list)
    , m_client(client)
{
}

SimilarSongs::~SimilarSongs()
{
    m_answer.cancel();
}

void SimilarSongs::find(const QStringList& artists)
{
    if (artists == m_artists) {
        return;
    }
    m_answer.cancel();
    ++m_request;
    m_artists = artists;
    m_asking = -1;
    m_isLooking = true;
    askAboutNext();
}

void SimilarSongs::clear()
{
    m_answer.cancel();
    ++m_request;
    m_artists.clear();
    show({});
}

void SimilarSongs::lookAgain()
{
    m_answer.cancel();
    ++m_request;
    m_artists.clear();
    m_isLooking = false;
}

void SimilarSongs::askAboutNext()
{
    if (++m_asking >= m_artists.size()) {
        show({});
        return;
    }
    const QString name = m_artists.at(m_asking);
    m_list.find(name).then(this, [this, name, request = m_request](const ListFindings& found) {
        if (request != m_request) {
            return;
        }
        const auto artist = std::find_if(found.artists.begin(), found.artists.end(), [&name](const ListedArtist& each) {
            return each.name.compare(name, Qt::CaseInsensitive) == 0;
        });
        if (artist == found.artists.end()) {
            askAboutNext();
            return;
        }
        askWhoIsLike(artist->id);
    });
}

void SimilarSongs::askWhoIsLike(const QString& artistId)
{
    m_answer = m_client.similarArtists(artistId);
    m_answer.then(this, [this, request = m_request](const Result<net::HttpResponse>& answer) {
        if (request != m_request) {
            return;
        }
        if (!answer) {
            // Asked again at the next find().
            m_artists.clear();
            m_isLooking = false;
            emit changed();
            return;
        }
        const Result<QList<catalog::CatalogItem>> similar = parseSimilarArtists(answer.value().body, MostSongs);
        findSongs(similar ? similar.value() : QList<catalog::CatalogItem>());
    });
}

void SimilarSongs::findSongs(const QList<catalog::CatalogItem>& artists)
{
    QStringList ids;
    for (const catalog::CatalogItem& artist : artists) {
        ids.append(artist.catalogId);
    }
    m_list.bestSongs(ids).then(this, [this, request = m_request](const QList<ListedSong>& songs) {
        if (request != m_request) {
            return;
        }
        if (songs.size() < FewestSongs) {
            askAboutNext();
            return;
        }
        catalog::Shelf shelf;
        shelf.id = ShelfId;
        shelf.title = QCoreApplication::translate("Melometa", "Because you like %1").arg(m_artists.at(m_asking));
        shelf.type = catalog::ResourceType::Song;
        for (const ListedSong& song : songs) {
            shelf.items.append(songItem(trackOf(song)));
        }
        show(std::move(shelf));
    });
}

void SimilarSongs::show(catalog::Shelf shelf)
{
    const bool wasEmpty = m_shelf.items.isEmpty();
    const bool wasLooking = std::exchange(m_isLooking, false);
    m_shelf = std::move(shelf);
    if (wasLooking || !wasEmpty || !m_shelf.items.isEmpty()) {
        emit changed();
    }
}

} // namespace lmp::core::melometa
