#include "core/account/services/ServiceGateway.h"

#include "core/account/services/EmbyService.h"
#include "core/account/services/JellyfinService.h"
#include "core/account/services/ServiceAnswers.h"
#include "core/account/services/ServiceHttp.h"
#include "core/account/services/ServiceLinks.h"
#include "core/account/services/SubsonicService.h"
#include "core/async/Coroutine.h"

#include <QJsonArray>
#include <QLatin1StringView>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

#include <array>
#include <optional>
#include <utility>

namespace lmp::core::account::services {

namespace {

using net::HttpMethod;
using Answer = ServiceGateway::Answer;

constexpr QLatin1StringView PlaylistsPath{"/v1/music/playlists"};
constexpr QLatin1StringView PlaylistSongs{"tracks"};
constexpr int NotModified = 304;

// What one request is about. Held until the answer, the service with it.
struct Request {
    std::shared_ptr<MusicService> service;
    AccountServer server;
    ServiceAccess access;
    HttpMethod method = HttpMethod::Get;
    QString path;
    QUrlQuery query;
    QJsonObject body;
    std::optional<QString> knownMark;

    [[nodiscard]] QString queryValue(const QString& name) const
    {
        return query.queryItemValue(name, QUrl::FullyDecoded);
    }
};

[[nodiscard]] Result<net::HttpResponse> answered(QByteArray body)
{
    return net::HttpResponse{200, {}, std::move(body)};
}

[[nodiscard]] Result<net::HttpResponse> done(const Result<void>& result)
{
    return result ? answered(QByteArrayLiteral("{}")) : Result<net::HttpResponse>(result.failure());
}

[[nodiscard]] Failure notHere()
{
    return Failure::of(FailureKind::NotFound, QStringLiteral("the service does not have this"), 404);
}

[[nodiscard]] Answer refused()
{
    return QtFuture::makeReadyValueFuture(Result<net::HttpResponse>(notHere()));
}

// The service's id of the song a request names; empty for another source's.
[[nodiscard]] QString songIdOf(const AccountServer& server, const QJsonObject& track)
{
    return songIdFrom(server, track.value(QLatin1StringView("sourceUrl")).toString());
}

[[nodiscard]] QStringList songIdsOf(const AccountServer& server, const QJsonValue& tracks)
{
    QStringList ids;
    for (const QJsonObject& track : objectsOf(tracks)) {
        const QString id = songIdOf(server, track);
        if (!id.isEmpty() && !ids.contains(id)) {
            ids.append(id);
        }
    }
    return ids;
}

Answer signIn(Request request)
{
    const QString name = textOf(request.body, QLatin1StringView("name"));
    const QString password = request.body.value(QLatin1StringView("password")).toString();
    const Result<QJsonObject> session = co_await request.service->signIn(request.access.address, name, password);
    if (!session) {
        co_return session.failure();
    }
    co_return answered(toJson({{QStringLiteral("access_token"), packSession(session.value())},
                               {QStringLiteral("token_type"), QStringLiteral("bearer")}}));
}

Answer user(Request request)
{
    const Result<ServiceUser> found = co_await request.service->user(request.access);
    co_return found ? answered(userAnswer(found.value())) : Result<net::HttpResponse>(found.failure());
}

Answer signOut(Request request)
{
    co_return done(co_await request.service->signOut(request.access));
}

Answer library(Request request)
{
    // Asked first: a change during the read then shows the next time.
    QString mark;
    if (request.knownMark) {
        const Result<QString> now = co_await request.service->libraryMark(request.access, *request.knownMark);
        mark = now ? now.value() : QString();
        if (!mark.isEmpty() && mark == *request.knownMark) {
            co_return net::HttpResponse{NotModified, {}, {}};
        }
    }
    const Result<ServiceLibrary> found = co_await request.service->library(request.access);
    if (!found) {
        co_return found.failure();
    }
    QByteArray body = co_await async::inBackground(
        [server = request.server, songs = found.value()]() { return libraryAnswer(server, songs); });
    co_return net::HttpResponse{200, {{LibraryMarkHeader.toByteArray(), mark.toLatin1()}}, std::move(body)};
}

Answer like(Request request, QString songId, bool liked)
{
    if (songId.isEmpty()) {
        co_return notHere();
    }
    co_return done(co_await request.service->setLiked(request.access, songId, liked));
}

// A failure that says nothing about the song itself: the rest would meet it too.
[[nodiscard]] bool stopsTheBatch(FailureKind kind)
{
    switch (kind) {
    case FailureKind::NotFound:
    case FailureKind::NotAvailable:
    case FailureKind::InvalidResponse:
    case FailureKind::Unknown:
        return false;
    default:
        return true;
    }
}

Answer recordPlays(Request request)
{
    QJsonArray accepted;
    for (const QJsonObject& event : objectsOf(request.body.value(QLatin1StringView("events")))) {
        const QString eventId = textOf(event, QLatin1StringView("eventId"));
        const ServicePlay play{
            .songId = songIdOf(request.server, event.value(QLatin1StringView("track")).toObject()),
            .playedAt = textOf(event, QLatin1StringView("playedAt")),
            .positionSeconds = event.value(QLatin1StringView("positionSec")).toDouble(),
        };
        if (!play.songId.isEmpty()) {
            const Result<void> recorded = co_await request.service->recordPlay(request.access, play);
            if (!recorded && stopsTheBatch(recorded.failure().kind)) {
                // What was told already must not be told again.
                if (accepted.isEmpty()) {
                    co_return recorded.failure();
                }
                break;
            }
        }
        accepted.append(eventId);
    }
    co_return answered(toJson({{QStringLiteral("accepted"), accepted}}));
}

Answer clearHistory(Request request)
{
    co_return done(co_await request.service->clearHistory(request.access));
}

Answer createPlaylist(Request request)
{
    const QString name = textOf(request.body, QLatin1StringView("name"));
    const QStringList songIds = songIdsOf(request.server, request.body.value(PlaylistSongs));
    const QString description = textOf(request.body, QLatin1StringView("description"));
    const Result<QString> created =
        co_await request.service->createPlaylist(request.access, name, description, songIds);
    if (!created) {
        co_return created.failure();
    }
    const QJsonObject playlist{{QStringLiteral("id"), created.value()},
                               {QStringLiteral("name"), name},
                               {QStringLiteral("description"), description},
                               {QStringLiteral("tracks"), QJsonArray::fromStringList(songIds)}};
    co_return answered(toJson({{QStringLiteral("playlist"), playlist}}));
}

Answer changePlaylist(Request request, QString playlistId)
{
    PlaylistChange change;
    if (request.body.contains(QLatin1StringView("name"))) {
        change.name = textOf(request.body, QLatin1StringView("name"));
    }
    if (request.body.contains(QLatin1StringView("description"))) {
        change.description = textOf(request.body, QLatin1StringView("description"));
    }
    if (request.body.contains(PlaylistSongs)) {
        change.songIds = songIdsOf(request.server, request.body.value(PlaylistSongs));
    }
    co_return done(co_await request.service->changePlaylist(request.access, playlistId, change));
}

Answer deletePlaylist(Request request, QString playlistId)
{
    co_return done(co_await request.service->deletePlaylist(request.access, playlistId));
}

Answer addToPlaylist(Request request, QString playlistId)
{
    const QString songId = songIdOf(request.server, request.body.value(QLatin1StringView("track")).toObject());
    if (songId.isEmpty()) {
        co_return notHere();
    }
    co_return done(co_await request.service->addToPlaylist(request.access, playlistId, songId));
}

Answer removeFromPlaylist(Request request, QString playlistId, QString songId)
{
    co_return done(co_await request.service->removeFromPlaylist(request.access, playlistId, songId));
}

// "/v1/music/playlists[/<id>[/tracks[/<song id>]]]"
[[nodiscard]] Answer playlistCall(const Request& request)
{
    QStringList parts;
    for (const QString& part : request.path.sliced(PlaylistsPath.size()).split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        parts.append(QUrl::fromPercentEncoding(part.toUtf8()));
    }
    if (parts.isEmpty()) {
        return request.method == HttpMethod::Post ? createPlaylist(request) : refused();
    }
    const QString& playlistId = parts.first();
    if (parts.size() == 1) {
        if (request.method == HttpMethod::Patch) {
            return changePlaylist(request, playlistId);
        }
        return request.method == HttpMethod::Delete ? deletePlaylist(request, playlistId) : refused();
    }
    if (parts.at(1) != PlaylistSongs) {
        return refused();
    }
    if (parts.size() == 2 && request.method == HttpMethod::Post) {
        return addToPlaylist(request, playlistId);
    }
    if (parts.size() == 3 && request.method == HttpMethod::Delete) {
        return removeFromPlaylist(request, playlistId, parts.at(2));
    }
    return refused();
}

// A service keeps no settings of this app: they stay as they are here.
[[nodiscard]] Answer preferences(const Request& request)
{
    return QtFuture::makeReadyValueFuture(answered(toJson({{QStringLiteral("preferences"), request.body}})));
}

Answer resolve(Request request)
{
    const QString songId = songIdFrom(request.server, textOf(request.body, QLatin1StringView("url")));
    if (songId.isEmpty()) {
        co_return notHere();
    }
    const Result<ServiceStream> stream = co_await request.service->stream(request.access, songId);
    co_return stream ? answered(streamAnswer(stream.value())) : Result<net::HttpResponse>(stream.failure());
}

Answer related(Request request)
{
    const QString songId = songIdFrom(request.server, request.queryValue(QStringLiteral("sourceUrl")));
    if (songId.isEmpty()) {
        co_return notHere();
    }
    const Result<QList<ServiceSong>> songs = co_await request.service->related(request.access, songId);
    co_return songs ? answered(songsAnswer(request.server, songs.value())) : Result<net::HttpResponse>(songs.failure());
}

Answer lyrics(Request request)
{
    const QString songId = songIdFrom(request.server, request.queryValue(QStringLiteral("sourceUrl")));
    if (songId.isEmpty()) {
        co_return answered(lyricsAnswer({}));
    }
    const Result<ServiceLyrics> found = co_await request.service->lyrics(request.access, songId);
    co_return found ? answered(lyricsAnswer(found.value())) : Result<net::HttpResponse>(found.failure());
}

Answer cover(Request request)
{
    const QString coverId = coverIdFrom(request.path);
    if (coverId.isEmpty()) {
        co_return notHere();
    }
    const Result<QByteArray> picture = co_await request.service->cover(request.access, coverId);
    co_return picture ? answered(picture.value()) : Result<net::HttpResponse>(picture.failure());
}

[[nodiscard]] Answer likeCall(const Request& request)
{
    if (request.method == HttpMethod::Delete) {
        return like(request, request.queryValue(QStringLiteral("id")), false);
    }
    return like(request, songIdOf(request.server, request.body.value(QLatin1StringView("track")).toObject()), true);
}

using Handler = Answer (*)(Request);

struct Route {
    HttpMethod method;
    QLatin1StringView path;
    Handler handler;
};

constexpr std::array Routes{
    Route{HttpMethod::Post, QLatin1StringView("/v1/auth/password"), &signIn},
    Route{HttpMethod::Get, QLatin1StringView("/v1/auth/me"), &user},
    Route{HttpMethod::Post, QLatin1StringView("/v1/auth/logout"), &signOut},
    Route{HttpMethod::Get, QLatin1StringView("/v1/music/library"), &library},
    Route{HttpMethod::Post, QLatin1StringView("/v1/music/history/batch"), &recordPlays},
    Route{HttpMethod::Delete, QLatin1StringView("/v1/music/history"), &clearHistory},
    Route{HttpMethod::Post, QLatin1StringView("/v1/music/resolve"), &resolve},
    Route{HttpMethod::Get, QLatin1StringView("/v1/music/related"), &related},
    Route{HttpMethod::Get, QLatin1StringView("/v1/music/lyrics"), &lyrics},
};

[[nodiscard]] Answer handle(const Request& request)
{
    for (const Route& route : Routes) {
        if (route.method == request.method && route.path == request.path) {
            return route.handler(request);
        }
    }
    if (request.path == QLatin1StringView("/v1/music/liked")) {
        return likeCall(request);
    }
    if (request.path == QLatin1StringView("/v1/music/preferences")) {
        return preferences(request);
    }
    if (request.path.startsWith(QLatin1StringView("/v1/music/art/"))) {
        return cover(request);
    }
    if (request.path == PlaylistsPath || request.path.startsWith(PlaylistsPath + QLatin1Char('/'))) {
        return playlistCall(request);
    }
    return refused();
}

// Keeps the service until it has answered.
QFuture<Result<AccountServer>> describeWith(std::shared_ptr<MusicService> service, AccountServerAddress address)
{
    co_return co_await service->describe(address);
}

} // namespace

bool playsFromTheWeb(const QString& fileType)
{
    static const QStringList kinds{QStringLiteral("mp3"),  QStringLiteral("flac"), QStringLiteral("m4a"),
                                   QStringLiteral("mp4"),  QStringLiteral("aac"),  QStringLiteral("wav"),
                                   QStringLiteral("ogg"),  QStringLiteral("oga"),  QStringLiteral("opus"),
                                   QStringLiteral("webm"), QStringLiteral("mka"),  QStringLiteral("wma")};
    return kinds.contains(fileType, Qt::CaseInsensitive);
}

QString songFilesStart(const AccountServer& server)
{
    switch (server.kind) {
    case AccountServerKind::Jellyfin:
    case AccountServerKind::Emby:
        return server.address() + QStringLiteral("/Audio/");
    case AccountServerKind::Subsonic:
        return server.address() + QStringLiteral("/rest/stream.view?");
    case AccountServerKind::Compatible:
        break;
    }
    return {};
}

ServiceGateway::ServiceGateway(net::IHttpTransport& transport)
    : m_jellyfin(std::make_shared<JellyfinService>(transport))
    , m_subsonic(std::make_shared<SubsonicService>(transport))
    , m_emby(std::make_shared<EmbyService>(transport))
{
}

std::shared_ptr<MusicService> ServiceGateway::serviceOf(AccountServerKind kind) const
{
    switch (kind) {
    case AccountServerKind::Jellyfin:
        return m_jellyfin;
    case AccountServerKind::Subsonic:
        return m_subsonic;
    case AccountServerKind::Emby:
        return m_emby;
    case AccountServerKind::Compatible:
        break;
    }
    return nullptr;
}

QFuture<Result<AccountServer>> ServiceGateway::describe(const AccountServerAddress& address)
{
    const std::shared_ptr<MusicService> service = serviceOf(address.kind);
    Q_ASSERT(service);
    return describeWith(service, address);
}

ServiceGateway::Answer ServiceGateway::answer(const AccountServer& server, const GatewayCall& call)
{
    const QUrl url(server.origin + call.pathAndQuery, QUrl::StrictMode);
    Request request;
    request.service = serviceOf(server.kind);
    Q_ASSERT(request.service);
    request.server = server;
    request.access = {.address = server.address(), .session = unpackSession(call.bearerSession)};
    request.method = call.method;
    request.path = url.path(QUrl::FullyEncoded);
    request.query = QUrlQuery(url);
    request.body = objectFrom(call.jsonBody);
    request.knownMark = call.knownMark;
    return handle(request);
}

} // namespace lmp::core::account::services
