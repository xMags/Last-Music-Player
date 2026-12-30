#pragma once

#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QFuture>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QtGlobal>

namespace lmp::core::melometa {

// The questions Melometa asks the free services, as requests. Answers come
// back as sent; MelometaParser reads them. Every value in an address is
// percent-encoded, and a call with an id that is not one fails with Unknown
// without sending anything.
//
// The futures are the transports' own, so cancelling one stops its request
// (see PacedTransport). Holds no state; the transports must outlive it.
class MelometaClient {
public:
    using Answer = QFuture<Result<net::HttpResponse>>;

    struct Transports {
        net::IHttpTransport& musicBrainz;
        net::IHttpTransport& listenBrainz;
        // Wikidata, Wikipedia and Wikimedia Commons.
        net::IHttpTransport& wikimedia;
        net::IHttpTransport& lrclib;
    };

    explicit MelometaClient(const Transports& transports);

    [[nodiscard]] Answer searchSongs(const QString& query);
    [[nodiscard]] Answer searchArtists(const QString& query);
    [[nodiscard]] Answer searchAlbums(const QString& query);
    // Albums, singles and EPs with this title by this artist.
    [[nodiscard]] Answer findAlbum(const QString& title, const QString& artist);

    // The artist's name, genres and links.
    [[nodiscard]] Answer artist(const QString& artistId);
    // Up to 100 of the artist's albums, singles and EPs.
    [[nodiscard]] Answer artistReleases(const QString& artistId);
    [[nodiscard]] Answer similarArtists(const QString& artistId);
    [[nodiscard]] Answer release(const QString& releaseId);
    [[nodiscard]] Answer releasesOfGroup(const QString& releaseGroupId);

    // Up to 10 recordings of the song with this title by this artist.
    [[nodiscard]] Answer findRecordings(const QString& title, const QString& artist);
    // The recording with the works it plays, and who wrote them.
    [[nodiscard]] Answer recordingWorks(const QString& recordingId);

    // `languages` as in parseArtistSources.
    [[nodiscard]] Answer artistSources(const QString& wikidataId, const QStringList& languages);
    [[nodiscard]] Answer article(const QString& language, const QString& title);
    [[nodiscard]] Answer photo(const QString& fileName);

    // The lyrics listed under exactly this title and artist, for a recording
    // within 2 seconds of `durationMs`; of any length when it is 0.
    [[nodiscard]] Answer lyrics(const QString& title, const QString& artist, qint64 durationMs);
    // Up to 20 songs with their lyrics.
    [[nodiscard]] Answer searchLyrics(const QString& title, const QString& artist);

private:
    Transports m_transports;
};

// A Wikipedia language code that may go in a host name: 2 to 12 of a to z
// and "-", starting and ending with a letter.
[[nodiscard]] bool isWikipediaLanguage(QStringView language);

} // namespace lmp::core::melometa
