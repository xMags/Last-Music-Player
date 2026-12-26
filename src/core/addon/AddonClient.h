#pragma once

#include "core/addon/AddonAnswers.h"
#include "core/addon/AddonContract.h"
#include "core/addon/AddonHomeAnswer.h"
#include "core/addon/AddonItemIdentity.h"
#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QFuture>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

#include <chrono>

namespace lmp::core::addon {

// One addon to ask: its address (as addonAddress gives it) and its key.
struct AddonConnection {
    QString addonId;
    QString baseUrl;
    QString key;
};

// What an addon's answer is for: whose listeners, and in which language.
struct AddonAudience {
    // Two lowercase letters, or empty for the whole world.
    QString country;
    // Such as "hi"; empty for the addon's own.
    QString language;

    friend bool operator==(const AddonAudience&, const AddonAudience&) = default;
};

// What radio plays more of. An id only means something to the addon it came
// from; another one goes by the song's details.
struct AddonRadioSeed {
    QString songId;
    QString artistId;
    // The song, or the artist alone (no title).
    Track song;
};

// The calls of a playback addon (docs/PLAYBACK_ADDONS.md). Requests carry the
// key in a header and are never redirected, so it cannot reach another host.
// Failures are the transport's; details never quote the key or the address.
//
// Holds no state between calls. The transport must outlive the client;
// futures finish on the transport's thread.
class AddonClient {
public:
    static constexpr std::chrono::milliseconds ManifestTimeout{std::chrono::seconds(10)};
    static constexpr std::chrono::milliseconds HomeTimeout{std::chrono::seconds(10)};
    static constexpr std::chrono::milliseconds SearchTimeout{std::chrono::seconds(15)};
    static constexpr std::chrono::milliseconds SuggestTimeout{std::chrono::seconds(3)};
    static constexpr std::chrono::milliseconds PageTimeout{std::chrono::seconds(20)};
    // An addon reads a long playlist page by page.
    static constexpr std::chrono::milliseconds ImportTimeout{std::chrono::minutes(3)};
    // An addon may have to fetch the song before it can answer.
    static constexpr std::chrono::milliseconds StreamTimeout{std::chrono::seconds(30)};

    explicit AddonClient(net::IHttpTransport& transport);

    // What the addon says it is to anybody; sends no key.
    [[nodiscard]] QFuture<Result<AddonManifest>> manifest(const QString& baseUrl);
    // The same for the owner of the key, who may be allowed less.
    [[nodiscard]] QFuture<Result<AddonManifest>> manifest(const AddonConnection& connection);
    // Whether the addon takes the key: Unauthorized when it does not.
    [[nodiscard]] QFuture<Result<void>> checkKey(const AddonConnection& connection);
    [[nodiscard]] QFuture<Result<QList<AddonSong>>> findSongs(const AddonConnection& connection, const Track& track);
    // The addon's rows for Home.
    [[nodiscard]] QFuture<Result<QList<AddonRow>>> homeRows(const AddonConnection& connection,
                                                            const QString& country = {});
    [[nodiscard]] QFuture<Result<AddonMoods>> moods(const AddonConnection& connection, const AddonAudience& audience);
    [[nodiscard]] QFuture<Result<AddonMoodPage>> moodPage(const AddonConnection& connection, const QString& id,
                                                          const AddonAudience& audience);

    [[nodiscard]] QFuture<Result<AddonFindings>> search(const AddonConnection& connection, const QString& query,
                                                        const QString& country);
    [[nodiscard]] QFuture<Result<QStringList>> suggest(const AddonConnection& connection, const QString& typed,
                                                       const QString& country);
    // The page of an artist, album, playlist or podcast.
    [[nodiscard]] QFuture<Result<catalog::Detail>> page(const AddonConnection& connection, AddonItemKind kind,
                                                        const QString& id, const QString& country);
    [[nodiscard]] QFuture<Result<QList<Track>>> radio(const AddonConnection& connection, const AddonRadioSeed& seed);
    // The list behind a link; InvalidResponse with status 400 when the addon
    // can't read such links.
    [[nodiscard]] QFuture<Result<catalog::Detail>> importLink(const AddonConnection& connection, const QString& link);
    // NotFound when the addon knows none. `songId` is the song's own id at
    // this addon, or empty.
    [[nodiscard]] QFuture<Result<AddonLyrics>> lyrics(const AddonConnection& connection, const Track& track,
                                                      const QString& songId);
    [[nodiscard]] QFuture<Result<QList<AddonSkip>>> skips(const AddonConnection& connection, const QString& songId);
    [[nodiscard]] QFuture<Result<QList<catalog::CatalogItem>>> podcasts(const AddonConnection& connection,
                                                                        const QString& country);
    // By name, or a country's when `name` is empty.
    [[nodiscard]] QFuture<Result<QList<Track>>> stations(const AddonConnection& connection, const QString& name,
                                                         const QString& country);

    // Asks the addon to get a song ready for later.
    [[nodiscard]] QFuture<Result<void>> prepare(const AddonConnection& connection, const QString& songId);
    // Whether the song streams now; reads none of it.
    [[nodiscard]] QFuture<Result<void>> checkStream(const AddonConnection& connection, const QString& songId);

    // The address the audio player opens. It carries the key, as the player
    // sends no headers of its own: never saved or logged.
    [[nodiscard]] static QUrl streamUrl(const AddonConnection& connection, const QString& songId);
    // The same for a copy to keep.
    [[nodiscard]] static QUrl downloadUrl(const AddonConnection& connection, const QString& songId);

private:
    struct Limits {
        std::chrono::milliseconds timeout;
        qint64 maxBytes = 0;
    };

    [[nodiscard]] QFuture<Result<net::HttpResponse>> get(const AddonConnection& connection, const QString& path,
                                                         const QUrlQuery& query, const Limits& limits);
    [[nodiscard]] QFuture<Result<net::HttpResponse>> post(const AddonConnection& connection, const QString& path,
                                                          const QByteArray& jsonBody, const Limits& limits);

    net::IHttpTransport& m_transport;
};

} // namespace lmp::core::addon
