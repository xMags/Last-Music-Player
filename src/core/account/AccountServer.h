#pragma once

#include "core/account/AccountUrlPolicy.h"

#include <QByteArray>
#include <QLatin1StringView>
#include <QString>
#include <QStringList>

#include <optional>

// A compatible account server that the user chose by address, instead of the
// service built into this app. It describes itself at GET /v1/server:
//
//   {"name": "Home Media",
//    "signIn": {"browser": true, "password": true},
//    "features": ["search", "lyrics", ...]}
//
// "browser": true is this app's own browser sign-in (/v1/sso/authorize and
// /v1/sso/token). A server may instead describe a standard OAuth 2 sign-in
// (authorization code with PKCE, for a public client):
//
//   "browser": {"authorizePath": "/oidc/auth", "tokenPath": "/oidc/token",
//               "clientId": "last-music-player", "sessionPath": "/v1/sign-in/key"}
//
// The token endpoint answers a form-encoded request; when "sessionPath" is
// given, its short-lived token is then sent there once (POST, as the bearer)
// for the long-lived session the app keeps. Every path is on the server's own
// origin.
//
// A server may also be a music service with an API of its own
// (AccountServerKind); what it offers is then written by this app
// (services/MusicService.h).
//
// Every such server offers the core of the account API: sign-in, the profile,
// the library with likes, history and playlists, preferences, playback
// (resolve and signed stream links) and artwork. "features" lists what it
// offers beyond that; the app hides everything a server does not list.
namespace lmp::core::account {

// The optional parts of the account API, by the name a server lists.
namespace features {
// The online catalogue: Home shelves, Browse, charts, region, catalogue
// artist, album and playlist pages, and search across all of it.
inline constexpr QLatin1StringView Catalog{"catalog"};
// GET /v1/music/search (songs only).
inline constexpr QLatin1StringView Search{"search"};
inline constexpr QLatin1StringView Lyrics{"lyrics"};
// GET /v1/music/related, for radio and autoplay.
inline constexpr QLatin1StringView Related{"related"};
// POST /v1/music/import.
inline constexpr QLatin1StringView Import{"import"};
inline constexpr QLatin1StringView Shares{"shares"};
// Controlling other devices (POST /v1/music/connect/ticket and its socket).
inline constexpr QLatin1StringView Connect{"connect"};
// The library artist list and following artists.
inline constexpr QLatin1StringView Artists{"artists"};

// What follows is only for a server that lists it; the built-in service has
// ways of its own.

// Answers for the country picked in this app: "country" in any catalogue
// call, two lowercase letters or "world".
inline constexpr QLatin1StringView Countries{"countries"};
// "apart=videos,podcasts,stations" in a search: these come in lists of their
// own, beside the songs and playlists.
inline constexpr QLatin1StringView SearchGroups{"search-groups"};
// GET /v1/music/podcasts, for the Podcasts page. The built-in service has
// podcasts and stations too, in a shape of its own (catalog/ServiceBroadcasts.h).
inline constexpr QLatin1StringView Podcasts{"podcasts"};
// GET /v1/music/stations, for the Live radio page.
inline constexpr QLatin1StringView Stations{"stations"};
// GET /v1/music/skips: the parts of a video that are not the song.
inline constexpr QLatin1StringView Skips{"skips"};
// Songs play as the files the server holds, from an address that carries the
// sign-in itself: it is never handed to another device, and there is no
// smaller version to ask for.
inline constexpr QLatin1StringView DirectFiles{"direct-files"};
// The server keeps its listening history for good: it has no call to clear it.
inline constexpr QLatin1StringView LastingHistory{"lasting-history"};
} // namespace features

// Whose API a server speaks.
enum class AccountServerKind : quint8 {
    // The account API of this app.
    Compatible,
    Jellyfin,
    Subsonic,
    Emby,
};

// A standard OAuth 2 browser sign-in on the server's own origin.
struct OAuthBrowserSignIn {
    QString authorizePath;
    QString tokenPath;
    QString clientId;
    // Empty when the token from tokenPath is the session itself.
    QString sessionPath;

    friend bool operator==(const OAuthBrowserSignIn&, const OAuthBrowserSignIn&) = default;
};

struct AccountServer {
    AccountServerKind kind = AccountServerKind::Compatible;
    // The trusted origin, without a trailing slash.
    QString origin;
    // Where a service's API starts on that origin: empty, or "/" and more
    // without a trailing slash. Always empty for a compatible server.
    QString path;
    // As the server names itself; never empty.
    QString name;
    bool browserSignIn = false;
    // How the browser sign-in works; nothing for this app's own protocol.
    std::optional<OAuthBrowserSignIn> oauth;
    bool passwordSignIn = false;
    // Known feature names only, each once, in the order listed.
    QStringList features;

    [[nodiscard]] bool hasFeature(QLatin1StringView feature) const { return features.contains(feature); }
    // A music service with an API of its own.
    [[nodiscard]] bool isService() const { return kind != AccountServerKind::Compatible; }
    [[nodiscard]] QString address() const { return origin + path; }

    friend bool operator==(const AccountServer&, const AccountServer&) = default;
};

// The http rule for an account server's addresses: a server the user typed
// may be plain http on this machine or the local network.
inline constexpr LoopbackHttp AccountServerHttp = LoopbackHttp::LocalNetwork;

// Where a typed address leads. A server may give the app an address of its
// own on a host it shares ("https://media.example.com/music"): `path` is where
// its description is read ("<origin><path>/v1/server"). Everything after that
// is on the origin itself, so both forms of the address are one server.
struct AccountServerAddress {
    // The trusted origin, without a trailing slash.
    QString origin;
    // Empty, or "/" and more, without a trailing slash.
    QString path;
    AccountServerKind kind = AccountServerKind::Compatible;

    friend bool operator==(const AccountServerAddress&, const AccountServerAddress&) = default;
};

// Reads an address as the user typed it: white space trimmed, a missing
// scheme taken as http for a local network host and https otherwise, and the
// origin trusted under AccountServerHttp (so a query, user name or public
// http address is refused). A path may hold letters, digits and "/._-".
// Nothing when the address cannot be used.
[[nodiscard]] std::optional<AccountServerAddress> accountServerAddressFromTyped(const QString& typed);

// The GET /v1/server answer for `origin`. Nothing when the body is not an
// object, the name is missing, longer than 80 characters or holds a control
// character, or the server offers neither sign-in. Unknown features are
// left out; a non-string entry rejects the answer.
[[nodiscard]] std::optional<AccountServer> parseAccountServer(const QByteArray& payload, const QString& origin);

// A name a server may have here: `name` trimmed and without control
// characters, at most 80 characters, or `fallback` when nothing is left.
[[nodiscard]] QString accountServerName(const QString& name, const QString& fallback);

// For the settings file, and back. Reading checks everything parsing does
// (the origin too) and gives nothing for anything else.
[[nodiscard]] QString serializeAccountServer(const AccountServer& server);
[[nodiscard]] std::optional<AccountServer> deserializeAccountServer(const QString& stored);

// Names a server on this device by its address: 16 characters of 0-9 and a-f.
[[nodiscard]] QString accountServerKey(const QString& address);

// The owner id a server's profile id is stored under on this device:
// "<server key>:<id>", where the key is taken from the address, so two
// servers' accounts never share local data. Empty when the result would be
// longer than an owner id may be (256 characters).
[[nodiscard]] QString scopedOwnerId(const QString& address, const QString& serverOwnerId);

} // namespace lmp::core::account
