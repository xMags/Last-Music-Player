#pragma once

#include "core/addon/AddonContract.h"
#include "core/addon/AddonHomeAnswer.h"
#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QFuture>
#include <QList>
#include <QString>
#include <QUrl>

#include <chrono>

namespace lmp::core::addon {

// One addon to ask: its address (as addonAddress gives it) and its key.
struct AddonConnection {
    QString addonId;
    QString baseUrl;
    QString key;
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
    // An addon may have to fetch the song before it can answer.
    static constexpr std::chrono::milliseconds StreamTimeout{std::chrono::seconds(30)};

    explicit AddonClient(net::IHttpTransport& transport);

    // What the addon says it is; sends no key.
    [[nodiscard]] QFuture<Result<AddonManifest>> manifest(const QString& baseUrl);
    // Whether the addon takes the key: Unauthorized when it does not.
    [[nodiscard]] QFuture<Result<void>> checkKey(const AddonConnection& connection);
    [[nodiscard]] QFuture<Result<QList<AddonSong>>> findSongs(const AddonConnection& connection, const Track& track);
    // The addon's rows for Home.
    [[nodiscard]] QFuture<Result<QList<AddonRow>>> homeRows(const AddonConnection& connection);
    // Asks the addon to get a song ready for later.
    [[nodiscard]] QFuture<Result<void>> prepare(const AddonConnection& connection, const QString& songId);
    // Whether the song streams now; reads none of it.
    [[nodiscard]] QFuture<Result<void>> checkStream(const AddonConnection& connection, const QString& songId);

    // The address the audio player opens. It carries the key, as the player
    // sends no headers of its own: never saved or logged.
    [[nodiscard]] static QUrl streamUrl(const AddonConnection& connection, const QString& songId);

private:
    [[nodiscard]] QFuture<Result<net::HttpResponse>> post(const AddonConnection& connection, const QString& path,
                                                          const QByteArray& jsonBody);

    net::IHttpTransport& m_transport;
};

} // namespace lmp::core::addon
