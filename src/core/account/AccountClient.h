#pragma once

#include "core/account/AccountMusicContract.h"
#include "core/account/AccountServer.h"
#include "core/account/AccountSessionProtocol.h"
#include "core/account/AccountSyncTransport.h"
#include "core/account/LibraryArtistContract.h"
#include "core/account/AccountUrlPolicy.h"
#include "core/account/Pkce.h"
#include "core/account/services/ServiceGateway.h"
#include "core/async/Result.h"
#include "core/config/PrivateConfig.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QFuture>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QtGlobal>

#include <chrono>

namespace lmp::core::account {

// One request to the account service.
struct AccountCall {
    net::HttpMethod method = net::HttpMethod::Get;
    // Must start with "/v1/"; it is appended to the configured origin as is,
    // so the caller percent-encodes every value it puts in the query.
    QString pathAndQuery;
    // Sent as "Authorization: Bearer <session>" when not empty.
    QString bearerSession;
    // Sent as UTF-8 JSON when not empty.
    QByteArray jsonBody;
    std::chrono::milliseconds timeout{std::chrono::seconds(20)};
    qint64 maxResponseBytes = 32 * 1024 * 1024;
    // Finish on the status and headers; the body is never read.
    bool headersOnly = false;
    // For the library of a music service (services::GatewayCall::knownMark).
    std::optional<QString> knownMark;
};

// The account service's HTTP API.
//
// Every request goes to the configured API origin only (never another host),
// carries "X-Requested-With" and "Accept: application/json", and is never
// redirected: a 3xx answer is a failure, so a bearer session cannot follow a
// redirect to another host. Failures are the transport's (net::HttpClient):
// the HTTP status and any Retry-After delay are on the Failure. A client
// without a trusted origin refuses every call with NotAvailable, and a path
// outside "/v1/" with Unknown, without sending anything.
//
// While the chosen server is a music service with an API of its own
// (AccountServer::isService), the same calls are answered by
// services::ServiceGateway in that service's words, and only that server is
// asked.
//
// Holds no state between calls. The transport must outlive the client;
// futures finish on the transport's thread.
//
// Music calls send the caller's JSON as given (build it with
// AccountMusicContract and remote::track_json) and put every id they place
// in a path or query through percent-encoding.
class AccountClient final : public AccountSyncTransport {
public:
    // The largest artwork the relay may return (12 MiB).
    static constexpr qint64 MaxArtworkBytes = 12LL * 1024 * 1024;
    // How many plays the library answer carries, so History and Most Played
    // are not held to the service's smaller default.
    static constexpr int LibraryHistoryLimit = 300;

    AccountClient(net::IHttpTransport& transport, const PrivateConfig& config,
                  LoopbackHttp loopback = loopbackHttpForThisBuild());

    // True when the API origin is a trusted origin.
    [[nodiscard]] bool isConfigured() const { return !m_baseOrigin.isEmpty(); }
    // This app was built with an account service of its own.
    [[nodiscard]] bool hasBuiltInService() const { return !m_builtInOrigin.isEmpty(); }
    // The API origin without a trailing slash, or empty.
    [[nodiscard]] QString baseOrigin() const { return m_baseOrigin; }

    // Points every later call at a server the user chose (AccountServer),
    // or, with nothing, back at the service built into this app. A chosen
    // server has no account page and streams from its own origin, which may
    // be plain http on the local network. Call on the GUI thread only, and
    // only while no session is signed in: a session belongs to the server
    // that issued it.
    void setServer(const std::optional<AccountServer>& server);
    // The chosen server; nothing while the built-in service is used.
    [[nodiscard]] const std::optional<AccountServer>& server() const { return m_server; }
    // Which stream links may be played.
    [[nodiscard]] AccountMediaTrust mediaTrust() const;

    // Asks a music service what it is, when `address` names one. Otherwise
    // GET <origin><path>/v1/server, without a session and whatever server is
    // chosen: what a server the user typed offers. InvalidResponse when the
    // answer is not a server description (parseAccountServer); NotAvailable
    // when the origin is not usable.
    [[nodiscard]] QFuture<Result<AccountServer>> describeServer(const AccountServerAddress& address);

    // "<frontend origin>/account", the page where the user manages the
    // account; empty when the build has no trusted frontend origin.
    [[nodiscard]] QUrl managementUrl() const;

    // The browser address that starts a sign-in (buildAccountAuthorizeUrl),
    // or empty when the client is not configured.
    [[nodiscard]] QString authorizeUrl(const QString& redirectUri, const PkceTransaction& transaction) const;

    // The request core every call goes through.
    [[nodiscard]] QFuture<Result<net::HttpResponse>> send(const AccountCall& call);

    // POST /v1/sso/token: trades the code from the browser for a bearer
    // session. InvalidResponse when the answer holds no valid session. On a
    // chosen server with an OAuth sign-in (AccountServer::oauth) the code
    // goes to its token path as a form instead, and the token, when the
    // server names a session path, is then traded there for the session.
    [[nodiscard]] QFuture<Result<QString>> exchangeCode(const QString& code, const QString& redirectUri,
                                                        const QString& verifier);

    // POST /v1/auth/password {"name", "password"}: signs in with a name and
    // password on a chosen server; the answer is read like exchangeCode's.
    // The password is sent only in the body and never logged.
    [[nodiscard]] QFuture<Result<QString>> signInWithPassword(const QString& name, const QString& password);

    // GET /v1/auth/me. InvalidResponse when the answer has no valid owner id.
    // On a chosen server the id is scoped to it (scopedOwnerId).
    [[nodiscard]] QFuture<Result<AccountProfile>> fetchProfile(const QString& bearerSession);

    // POST /v1/auth/logout: ends the session on the service.
    [[nodiscard]] QFuture<Result<void>> logout(const QString& bearerSession);

    // Library sync (AccountSyncTransport). The library is asked for with
    // "?historyLimit=" LibraryHistoryLimit. Liking needs a valid track object
    // and unliking a remote id; otherwise nothing is sent (Unknown).
    [[nodiscard]] QFuture<Result<ParsedAccountLibrary>>
    fetchLibrary(const QString& bearerSession, const std::optional<QString>& knownMark = std::nullopt) override;
    [[nodiscard]] QFuture<Result<void>> setLiked(const QString& bearerSession, const QByteArray& trackJson,
                                                 bool liked, const QString& remoteId) override;
    [[nodiscard]] QFuture<Result<QStringList>> postHistoryBatch(const QString& bearerSession,
                                                                const QByteArray& batchJson,
                                                                const QStringList& submittedEventIds) override;
    [[nodiscard]] QFuture<Result<PortablePreferences>> fetchPreferences(const QString& bearerSession) override;
    [[nodiscard]] QFuture<Result<PortablePreferences>> putPreferences(const QString& bearerSession,
                                                                      const QByteArray& preferencesJson) override;

    // POST /v1/music/playlists. The new playlist; InvalidResponse when the
    // answer names none.
    [[nodiscard]] QFuture<Result<AccountPlaylist>> createPlaylist(const QString& bearerSession,
                                                                  const QByteArray& playlistJson);
    // PATCH /v1/music/playlists/<id>: a rename ({"name"}) or a replacement
    // (account::serializePlaylistReplacement).
    [[nodiscard]] QFuture<Result<void>> updatePlaylist(const QString& bearerSession, const QString& playlistId,
                                                       const QByteArray& playlistJson);
    // DELETE /v1/music/playlists/<id>.
    [[nodiscard]] QFuture<Result<void>> deletePlaylist(const QString& bearerSession, const QString& playlistId);
    // POST /v1/music/playlists/<id>/tracks {"track": ...}.
    [[nodiscard]] QFuture<Result<void>> addPlaylistTrack(const QString& bearerSession, const QString& playlistId,
                                                         const QByteArray& trackJson);
    // DELETE /v1/music/playlists/<id>/tracks/<track id>: only that song goes,
    // so songs another device added meanwhile stay.
    [[nodiscard]] QFuture<Result<void>> removePlaylistTrack(const QString& bearerSession, const QString& playlistId,
                                                            const QString& trackId);

    // POST /v1/music/resolve {"url"[, "quality": "low"]}: the answer as sent,
    // for the caller to read.
    [[nodiscard]] QFuture<Result<QByteArray>> resolve(const QString& bearerSession, const QString& sourceUrl,
                                                      bool lowQuality = false);
    // The same with "background": true, for a song that comes later.
    [[nodiscard]] QFuture<Result<void>> prepareSong(const QString& bearerSession, const QString& sourceUrl,
                                                    bool lowQuality);
    // GET /v1/music/related?sourceUrl=<address>: the answer as sent.
    [[nodiscard]] QFuture<Result<QByteArray>> related(const QString& bearerSession, const QString& sourceUrl);
    // POST /v1/music/import {"url"}: the answer as sent.
    [[nodiscard]] QFuture<Result<QByteArray>> importCollection(const QString& bearerSession,
                                                               const QString& sourceUrl);
    // GET /v1/music/artwork?url=<address>: the image bytes, at most
    // MaxArtworkBytes (InvalidResponse beyond).
    [[nodiscard]] QFuture<Result<QByteArray>> artwork(const QString& bearerSession, const QString& artworkUrl);
    // GET /v1/music/library/artists?... (libraryArtistListPath), 5 s. The
    // page as read (`valid` false when it was not accepted); a request the
    // path refuses sends nothing (Unknown).
    [[nodiscard]] QFuture<Result<LibraryArtistPage>> libraryArtists(const QString& bearerSession,
                                                                     const LibraryArtistListRequest& request);
    // GET /v1/music/library/artists/<public id>/tracks, 5 s. InvalidResponse
    // when the answer is not a song list.
    [[nodiscard]] QFuture<Result<QList<AccountLibraryTrack>>> libraryArtistTracks(const QString& bearerSession,
                                                                                const QString& publicArtistId);
    // PUT (follow) or DELETE (unfollow) /v1/music/library/artists/<public
    // id>/follow, 5 s.
    [[nodiscard]] QFuture<Result<void>> setArtistFollowed(const QString& bearerSession, const QString& publicArtistId,
                                                          bool followed);

    // GET LanguageCatalogPath: the content language catalogue as sent.
    [[nodiscard]] QFuture<Result<QByteArray>> languageCatalog(const QString& bearerSession);
    // GET /v1/music/catalog/artists/suggested?storefront=<region>: as sent.
    [[nodiscard]] QFuture<Result<QByteArray>> suggestedArtists(const QString& bearerSession, const QString& region);
    // PUT /v1/music/artist-follow {"artist": {provider, name, catalogId?,
    // sourceUrl?, artworkUrl?}}: follows an artist known by its catalogue
    // identity. Without a provider, or without both a catalogue id and an
    // address, nothing is sent (Unknown).
    // The followed artist's public id (empty when the answer names none).
    [[nodiscard]] QFuture<Result<QString>> followArtistByIdentity(const QString& bearerSession,
                                                               const LibraryArtistIdentity& identity,
                                                               const QString& artworkUrl);
    // GET /v1/music/preferences, the answer as sent (the welcome flow reads
    // fields the portable preferences do not hold).
    [[nodiscard]] QFuture<Result<QByteArray>> preferencesDocument(const QString& bearerSession);
    // PUT /v1/music/preferences with `json` as given.
    [[nodiscard]] QFuture<Result<void>> savePreferencesDocument(const QString& bearerSession, const QByteArray& json);
    // DELETE /v1/music/history: the account's whole play history.
    [[nodiscard]] QFuture<Result<void>> clearHistory(const QString& bearerSession);

    // GET <cover link path> (net::accountCoverLinkPath): the image bytes, at
    // most MaxArtworkBytes. Anything that is not a cover link sends nothing
    // (Unknown).
    [[nodiscard]] QFuture<Result<QByteArray>> coverArt(const QString& bearerSession, const QString& coverLinkPath);
    // GET /v1/music/stream?url=<address>, headers only: the status of a
    // stream that answers 2xx; the audio is never downloaded.
    [[nodiscard]] QFuture<Result<int>> probeStream(const QString& bearerSession, const QString& streamUrl);

private:
    // A request to a path on the chosen server outside "/v1/" (its OAuth
    // endpoints), with the same headers and limits as send().
    [[nodiscard]] static net::HttpRequest serverRequest(const QString& origin, const QString& path, QByteArray body,
                                                        const QByteArray& contentType, const QString& bearer);
    [[nodiscard]] QFuture<Result<QString>> exchangeOAuthCode(const QString& code, const QString& redirectUri,
                                                             const QString& verifier);

    net::IHttpTransport& m_transport;
    services::ServiceGateway m_services;
    QString m_builtInOrigin;
    QString m_builtInFrontendOrigin;
    QString m_builtInMediaOrigin;
    LoopbackHttp m_builtInLoopback;
    std::optional<AccountServer> m_server;
    QString m_baseOrigin;
    QString m_frontendOrigin;
    LoopbackHttp m_loopback;
};

} // namespace lmp::core::account
