#include "core/melometa/MelometaSearch.h"

#include "core/melometa/MelometaItems.h"
#include "core/melometa/MelometaParser.h"
#include "core/melometa/SongListStore.h"
#include "core/melometa/WordIndex.h"

#include <QLatin1StringView>

#include <algorithm>
#include <utility>

namespace lmp::core::melometa {

namespace {

[[nodiscard]] QString wordsOf(const QString& text)
{
    return searchWords(text).join(QLatin1Char(' '));
}

// Tells a result apart from the others of its kind by what the user reads.
[[nodiscard]] QString shownKey(QLatin1StringView kind, const QString& name, const QString& by)
{
    return kind + QLatin1Char('\n') + wordsOf(name) + QLatin1Char('\n') + wordsOf(by);
}

} // namespace

MelometaSearch::MelometaSearch(SongListStore& list, MelometaClient& client, std::chrono::milliseconds onlineDelay,
                               QObject* parent)
    : QObject(parent)
    , m_list(list)
    , m_client(client)
{
    m_onlineDelay.setSingleShot(true);
    m_onlineDelay.setInterval(onlineDelay);
    connect(&m_onlineDelay, &QTimer::timeout, this, &MelometaSearch::askOnline);
}

MelometaSearch::~MelometaSearch()
{
    cancel();
}

void MelometaSearch::start(const QString& query, OnResults onResults)
{
    cancel();
    m_query = query;
    m_onResults = std::move(onResults);
    m_results = {};
    m_shown.clear();
    m_list.find(query).then(this, [this, search = m_search](const ListFindings& findings) {
        if (search != m_search) {
            return;
        }
        addFromList(findings);
        report();
        m_onlineDelay.start();
    });
}

void MelometaSearch::cancel()
{
    ++m_search;
    m_onlineDelay.stop();
    m_onResults = {};
    // Taken out of the services' queues, or stopped when already sent.
    m_songAnswer.cancel();
    m_artistAnswer.cancel();
    m_albumAnswer.cancel();
}

void MelometaSearch::retryAlbums()
{
    if (m_onResults && m_results.albums == Progress::Failed) {
        m_results.albums = Progress::Waiting;
        askForAlbums();
        report();
    }
}

void MelometaSearch::addFromList(const ListFindings& findings)
{
    for (const ListedSong& song : findings.songs) {
        addSong(trackOf(song));
    }
    for (const ListedArtist& artist : findings.artists) {
        addArtist(artistItem(artist.id, artist.name));
    }
    for (const ListedAlbum& album : findings.albums) {
        addAlbum(releaseItem(album));
    }
    chooseTop();
}

void MelometaSearch::chooseTop()
{
    catalog::SearchAll& found = m_results.found;
    // Once chosen it stays: a card that changes under the pointer is worse
    // than a slightly better one.
    if (!found.topKind.isEmpty()) {
        return;
    }
    const QString query = wordsOf(m_query);
    const auto artist = std::find_if(found.artists.cbegin(), found.artists.cend(),
                                     [&query](const catalog::CatalogItem& item) { return wordsOf(item.title) == query; });
    if (artist != found.artists.cend()) {
        found.topKind = QStringLiteral("artist");
        found.topItem = *artist;
    } else if (!found.songs.isEmpty()) {
        found.topKind = QStringLiteral("song");
        found.topSongIndex = 0;
    }
}

void MelometaSearch::askOnline()
{
    m_songAnswer = m_client.searchSongs(m_query);
    m_songAnswer.then(this, [this, search = m_search](const Answer& answer) {
        if (search == m_search) {
            addSongs(answer);
            report();
        }
    });
    // MusicBrainz takes one question a second: the artist is not asked for
    // when the list knows them by exactly this name.
    if (m_results.found.topKind == QLatin1StringView("artist")) {
        m_results.artists = Progress::Done;
    }
    askForAlbums();
    if (m_results.artists == Progress::Done) {
        return;
    }
    m_artistAnswer = m_client.searchArtists(m_query);
    m_artistAnswer.then(this, [this, search = m_search](const Answer& answer) {
        if (search == m_search) {
            addArtists(answer);
            report();
        }
    });
}

void MelometaSearch::askForAlbums()
{
    m_albumAnswer = m_client.searchAlbums(m_query);
    m_albumAnswer.then(this, [this, search = m_search](const Answer& answer) {
        if (search == m_search) {
            addAlbums(answer);
            report();
        }
    });
}

void MelometaSearch::addSongs(const Answer& answer)
{
    const Result<QList<Track>> songs = answer ? parseSongSearch(answer.value().body) : answer.failure();
    m_results.songs = songs ? Progress::Done : Progress::Failed;
    if (!songs) {
        return;
    }
    for (const Track& song : songs.value().mid(0, OnlineSongLimit)) {
        addSong(song);
    }
    chooseTop();
}

void MelometaSearch::addArtists(const Answer& answer)
{
    const Result<QList<catalog::CatalogItem>> artists =
        answer ? parseArtistSearch(answer.value().body) : answer.failure();
    m_results.artists = artists ? Progress::Done : Progress::Failed;
    if (!artists) {
        return;
    }
    for (const catalog::CatalogItem& artist : artists.value()) {
        addArtist(artist);
    }
    chooseTop();
}

void MelometaSearch::addAlbums(const Answer& answer)
{
    const Result<QList<ReleaseGroup>> albums = answer ? parseAlbumSearch(answer.value().body) : answer.failure();
    m_results.albums = albums ? Progress::Done : Progress::Failed;
    if (!albums) {
        return;
    }
    for (const ReleaseGroup& album : albums.value()) {
        addAlbum(releaseGroupItem(album));
    }
}

void MelometaSearch::addSong(const Track& track)
{
    const QString key = shownKey(QLatin1StringView("song"), track.title, track.artist);
    if (!m_shown.contains(key)) {
        m_shown.insert(key);
        m_results.found.songs.append(track);
    }
}

void MelometaSearch::addArtist(const catalog::CatalogItem& artist)
{
    // By id: two artists may well share a name.
    const QString key = QLatin1StringView("artist\n") + artist.catalogId;
    if (!m_shown.contains(key)) {
        m_shown.insert(key);
        m_results.found.artists.append(artist);
    }
}

void MelometaSearch::addAlbum(const catalog::CatalogItem& album)
{
    const QString key = shownKey(QLatin1StringView("album"), album.title, catalog::bylineOf(album));
    if (!m_shown.contains(key)) {
        m_shown.insert(key);
        m_results.found.albums.append(album);
    }
}

void MelometaSearch::report()
{
    // A copy: the callback may start the next search.
    const OnResults onResults = m_onResults;
    if (onResults) {
        onResults(m_results);
    }
}

} // namespace lmp::core::melometa
