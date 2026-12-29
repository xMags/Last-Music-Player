#pragma once

#include "core/account/LibraryArtistContract.h"
#include "core/async/Result.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/lyrics/LyricsService.h"
#include "core/model/Track.h"
#include "core/model/TrackKeys.h"

#include <QByteArray>
#include <QFuture>
#include <QString>

#include <functional>
#include <optional>

namespace lmp::core {
namespace account {
class AccountClient;
class AccountSessionService;
} // namespace account
namespace catalog {
class CatalogClient;
} // namespace catalog
namespace mode {
class ModeService;
} // namespace mode
} // namespace lmp::core

namespace lmp::core::remote {

// The one way to the account service's music: search, related songs,
// resolving a link, lyrics, album pages and importing a link. Outside Account
// mode a call is refused with NotAvailable before anything is sent, and so is
// one the current Capabilities do not allow.
//
// Every call is stamped with the mode scope and the account session it
// started in: an answer that arrives after the mode, the owner or the session
// changed is turned into Cancelled, and a 401 signs that session out (when it
// is still the current one).
//
// GUI thread only; the dependencies must outlive the service.
class RemoteMusicService {
public:
    struct Deps {
        mode::ModeService& mode;
        account::AccountSessionService& session;
        account::AccountClient& account;
        catalog::CatalogClient& catalog;
    };

    explicit RemoteMusicService(Deps deps);

    // Songs for a query: {"results": [...]} or the account's own shape.
    [[nodiscard]] QFuture<Result<QByteArray>> search(const QString& query);
    // Songs that follow `seed` (autoplay, mixes), by its link and its server
    // reference when it has one.
    [[nodiscard]] QFuture<Result<QByteArray>> related(const Track& seed);
    // A song link to a playable song; `lowQuality` asks the account service
    // for the smaller stream.
    [[nodiscard]] QFuture<Result<QByteArray>> resolve(const QString& sourceUrl, bool lowQuality = false);
    // Tells the built-in service that this link is played soon. Nobody waits for it, so a
    // failure is not told; nothing is sent to a chosen server.
    void prepare(const QString& sourceUrl, bool lowQuality);
    // The station or episode that the built-in service plays for `track`; nothing
    // for anything else, and nothing beside a chosen server.
    [[nodiscard]] std::optional<catalog::ServiceBroadcast> broadcastOf(const Track& track) const;
    // Where it plays from now (catalog::parseBroadcastAddress).
    [[nodiscard]] QFuture<Result<QByteArray>> broadcastAddress(const catalog::ServiceBroadcast& broadcast);
    [[nodiscard]] QFuture<Result<QByteArray>> lyrics(const lyrics::LyricsQuery& query);
    [[nodiscard]] QFuture<Result<QByteArray>> albumDetail(const account::LibraryArtistIdentity& identity,
                                                          const QString& artist = {});
    // An album or playlist link to its songs.
    [[nodiscard]] QFuture<Result<QByteArray>> importCollection(const QString& url);

    // A key naming the current scope ("<source>:<generation>"), for caches
    // that must not mix answers from different sources; empty in Local mode.
    [[nodiscard]] QString scopeKey() const;
    // Where a song would be downloaded from now.
    [[nodiscard]] track_keys::DownloadScope downloadScope() const;

private:
    using AccountCall = std::function<QFuture<Result<QByteArray>>(const QString& bearer)>;

    [[nodiscard]] QFuture<Result<QByteArray>> ask(bool allowed, const AccountCall& call);

    Deps m_deps;
};

} // namespace lmp::core::remote
