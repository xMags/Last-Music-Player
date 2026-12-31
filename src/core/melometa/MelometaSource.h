#pragma once

#include "core/melometa/DailyLists.h"
#include "core/melometa/MelometaAlbums.h"
#include "core/melometa/MelometaClient.h"
#include "core/melometa/MelometaLyrics.h"
#include "core/melometa/MelometaPages.h"
#include "core/melometa/MelometaSearch.h"
#include "core/melometa/PacedTransport.h"
#include "core/melometa/SimilarSongs.h"
#include "core/melometa/SongListStore.h"
#include "core/melometa/Songwriters.h"
#include "core/net/StoredAnswers.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <functional>

namespace lmp::core {
class PlaybackClock;
}

namespace lmp::core::melometa {

// Everything the Melometa music source is made of, put together: the song
// list and the day's lists on this PC, and a queue and stored answers for each free service.
//
// GUI thread only. The transport and the clock outlive it.
class MelometaSource {
public:
    struct Dependencies {
        net::IHttpTransport& transport;
        PlaybackClock& clock;
        // Names the app to the services.
        QByteArray userAgent;
        QString songListFile;
        QString dailyListsFile;
        // Whose artists the day's lists should hold (DailyListsStore).
        std::function<QString()> homeCountry;
        QString answersFolder;
        // Wikipedia languages, best first.
        QStringList languages;
    };

    explicit MelometaSource(const Dependencies& dependencies);

    [[nodiscard]] SongListStore& songList() { return m_list; }
    [[nodiscard]] DailyListsStore& dailyLists() { return m_dailyLists; }
    [[nodiscard]] MelometaSearch& search() { return m_search; }
    // Another search for what is being typed: it asks the online services only after a long
    // pause, and never disturbs the first.
    [[nodiscard]] MelometaSearch& typingSearch() { return m_typingSearch; }
    [[nodiscard]] MelometaPages& pages() { return m_pages; }
    [[nodiscard]] SimilarSongs& similarSongs() { return m_similarSongs; }
    [[nodiscard]] MelometaLyrics& lyrics() { return m_lyrics; }
    [[nodiscard]] Songwriters& songwriters() { return m_songwriters; }
    [[nodiscard]] MelometaAlbums& albums() { return m_albums; }

private:
    PacedTransport m_musicBrainz;
    PacedTransport m_listenBrainz;
    PacedTransport m_wikimedia;
    PacedTransport m_lrclib;
    net::StoredAnswers m_storedMusicBrainz;
    net::StoredAnswers m_storedListenBrainz;
    net::StoredAnswers m_storedWikimedia;
    net::StoredAnswers m_storedLrclib;
    MelometaClient m_client;
    SongListStore m_list;
    DailyListsStore m_dailyLists;
    MelometaSearch m_search;
    MelometaSearch m_typingSearch;
    MelometaPages m_pages;
    SimilarSongs m_similarSongs;
    MelometaLyrics m_lyrics;
    Songwriters m_songwriters;
    MelometaAlbums m_albums;
};

// The Wikipedia languages for a system language ("pt_BR"): its own, then
// English.
[[nodiscard]] QStringList wikipediaLanguages(const QString& localeName);

} // namespace lmp::core::melometa
