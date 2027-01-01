#include "core/account/services/JellyfinService.h"

#include "core/account/services/ServiceAnswers.h"
#include "core/account/services/ServiceHttp.h"
#include "core/app/AppIdentity.h"
#include "core/async/Coroutine.h"

#include <QJsonArray>
#include <QLatin1StringView>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <utility>

namespace lmp::core::account::services {

namespace {

using net::HttpMethod;

constexpr QLatin1StringView Id{"Id"};
constexpr QLatin1StringView Name{"Name"};
constexpr QLatin1StringView Items{"Items"};

// What a session keeps.
constexpr QLatin1StringView UserKey{"user"};
constexpr QLatin1StringView TokenKey{"token"};
constexpr QLatin1StringView DeviceKey{"device"};

// Each page makes the server sort its whole library again, so few large ones.
constexpr int SongsPerPage = 5000;
constexpr int RelatedSongs = 25;
constexpr double TicksPerSecond = 10'000'000.0;
constexpr double TicksPerMillisecond = 10'000.0;
constexpr qint64 LargestCover = 12LL * 1024 * 1024;

[[nodiscard]] QString encoded(const QString& value)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(value));
}

// Who calls. A server names its signed-in devices after this.
[[nodiscard]] QByteArray authorization(const QString& deviceId, const QString& token = {})
{
    QString text = QStringLiteral("MediaBrowser Client=\"Last Music Player\", Device=\"PC\", DeviceId=\"%1\", Version=\"%2\"")
                       .arg(deviceId, AppIdentity::version());
    if (!token.isEmpty()) {
        text += QStringLiteral(", Token=\"%1\"").arg(token);
    }
    return text.toUtf8();
}

[[nodiscard]] QString userOf(const ServiceAccess& access)
{
    return encoded(textOf(access.session, UserKey));
}

[[nodiscard]] QString firstArtistId(const QJsonObject& song)
{
    const QList<QJsonObject> artists = objectsOf(song.value(QLatin1StringView("ArtistItems")));
    return artists.isEmpty() ? QString() : textOf(artists.first(), Id);
}

[[nodiscard]] QString artistsOf(const QJsonObject& song)
{
    QStringList names;
    for (const QJsonValue name : song.value(QLatin1StringView("Artists")).toArray()) {
        names.append(name.toString());
    }
    return names.isEmpty() ? textOf(song, QLatin1StringView("AlbumArtist")) : names.join(QStringLiteral(", "));
}

// The item whose picture a song shows: its album, else the song itself.
[[nodiscard]] QString coverOf(const QJsonObject& song)
{
    if (!textOf(song, QLatin1StringView("AlbumPrimaryImageTag")).isEmpty()) {
        return textOf(song, QLatin1StringView("AlbumId"));
    }
    const QJsonObject ownPictures = song.value(QLatin1StringView("ImageTags")).toObject();
    return ownPictures.contains(QLatin1StringView("Primary")) ? textOf(song, Id) : QString();
}

[[nodiscard]] ServiceSong songOf(const QJsonObject& item)
{
    const QJsonObject userData = item.value(QLatin1StringView("UserData")).toObject();
    ServiceSong song;
    song.id = textOf(item, Id);
    song.title = textOf(item, Name);
    song.artist = artistsOf(item);
    song.album = textOf(item, QLatin1StringView("Album"));
    song.albumId = textOf(item, QLatin1StringView("AlbumId"));
    song.artistId = firstArtistId(item);
    song.genre = item.value(QLatin1StringView("Genres")).toArray().first().toString();
    song.coverId = coverOf(item);
    song.durationSeconds = item.value(QLatin1StringView("RunTimeTicks")).toDouble() / TicksPerSecond;
    song.addedAt = timeOf(item, QLatin1StringView("DateCreated"));
    song.lastPlayedAt = timeOf(userData, QLatin1StringView("LastPlayedDate"));
    song.playCount = std::max(0, userData.value(QLatin1StringView("PlayCount")).toInt());
    song.liked = userData.value(QLatin1StringView("IsFavorite")).toBool();
    return song;
}

// Emby has only the time of any change.
[[nodiscard]] QString lastChangeOf(const QJsonObject& playlist)
{
    const QString lastAdded = timeOf(playlist, QLatin1StringView("DateLastMediaAdded"));
    return lastAdded.isEmpty() ? timeOf(playlist, QLatin1StringView("DateModified")) : lastAdded;
}

[[nodiscard]] QList<ServiceSong> songsOf(const QList<QJsonObject>& items)
{
    QList<ServiceSong> songs;
    songs.reserve(items.size());
    for (const QJsonObject& item : items) {
        songs.append(songOf(item));
    }
    return songs;
}

// A file's kinds as a server lists them: "mov,mp4,m4a,3gp".
[[nodiscard]] bool playsFromTheWebAsItIs(const QString& containers)
{
    const QStringList kinds = containers.split(QLatin1Char(','), Qt::SkipEmptyParts);
    return kinds.isEmpty() || std::any_of(kinds.cbegin(), kinds.cend(), playsFromTheWeb);
}

[[nodiscard]] ServiceStream streamOf(const QJsonObject& song)
{
    ServiceStream stream;
    const QList<QJsonObject> files = objectsOf(song.value(QLatin1StringView("MediaSources")));
    if (files.isEmpty()) {
        return stream;
    }
    for (const QJsonObject& part : objectsOf(files.first().value(QLatin1StringView("MediaStreams")))) {
        if (textOf(part, QLatin1StringView("Type")) != QLatin1StringView("Audio")) {
            continue;
        }
        stream.codec = textOf(part, QLatin1StringView("Codec"));
        stream.bitDepth = part.value(QLatin1StringView("BitDepth")).toInt();
        stream.sampleRate = part.value(QLatin1StringView("SampleRate")).toInt();
        stream.bitrate = part.value(QLatin1StringView("BitRate")).toInt();
        break;
    }
    return stream;
}

} // namespace

QFuture<Result<net::HttpResponse>> JellyfinService::call(ServiceAccess access, HttpMethod method, QString path,
                                                         QJsonObject body)
{
    ServiceRequest request;
    request.method = method;
    request.url = access.address + path;
    request.headers = {{QByteArrayLiteral("Authorization"),
                        authorization(textOf(access.session, DeviceKey), textOf(access.session, TokenKey))},
                       {QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json")}};
    if (method == HttpMethod::Post) {
        request.headers.append({QByteArrayLiteral("Content-Type"), QByteArrayLiteral("application/json")});
    }
    if (!body.isEmpty()) {
        request.body = toJson(body);
    }
    return send(m_transport, std::move(request));
}

MusicService::Answer<QJsonObject> JellyfinService::read(ServiceAccess access, QString pathAndQuery)
{
    ServiceRequest request;
    request.url = access.address + pathAndQuery;
    request.headers = {{QByteArrayLiteral("Authorization"),
                        authorization(textOf(access.session, DeviceKey), textOf(access.session, TokenKey))},
                       {QByteArrayLiteral("Accept"), QByteArrayLiteral("application/json")}};
    return askObject(m_transport, std::move(request));
}

QFuture<Result<void>> JellyfinService::tell(ServiceAccess access, HttpMethod method, QString path, QJsonObject body)
{
    const Result<net::HttpResponse> answer =
        co_await call(std::move(access), method, std::move(path), std::move(body));
    co_return answer ? Result<void>::success() : Result<void>(answer.failure());
}

MusicService::Answer<AccountServer> JellyfinService::describe(AccountServerAddress address)
{
    address = withoutWebPage(std::move(address));
    const Result<QJsonObject> answer = co_await publicInfo(address);
    if (!answer) {
        co_return answer.failure();
    }
    const QString product = textOf(answer.value(), QLatin1StringView("ProductName"));
    if (!product.contains(QLatin1StringView("Jellyfin"), Qt::CaseInsensitive)) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("not a Jellyfin server"));
    }
    co_return serverAt(address, AccountServerKind::Jellyfin, answer.value(), QStringLiteral("Jellyfin"));
}

AccountServerAddress JellyfinService::withoutWebPage(AccountServerAddress address)
{
    for (const QLatin1StringView end : {QLatin1StringView("/index.html"), QLatin1StringView("/web")}) {
        if (address.path.endsWith(end)) {
            address.path.chop(end.size());
        }
    }
    return address;
}

MusicService::Answer<QJsonObject> JellyfinService::publicInfo(AccountServerAddress address)
{
    ServiceRequest request;
    request.url = address.origin + address.path + QStringLiteral("/System/Info/Public");
    return askObject(m_transport, std::move(request));
}

AccountServer JellyfinService::serverAt(const AccountServerAddress& address, AccountServerKind kind,
                                        const QJsonObject& publicInfo, const QString& product)
{
    AccountServer server;
    server.kind = kind;
    server.origin = address.origin;
    server.path = address.path;
    server.name = accountServerName(textOf(publicInfo, QLatin1StringView("ServerName")), product);
    server.passwordSignIn = true;
    server.features = {features::Lyrics, features::Related, features::DirectFiles};
    return server;
}

MusicService::Answer<QString> JellyfinService::serverTime(ServiceAccess access)
{
    const Result<QJsonObject> time = co_await read(std::move(access), QStringLiteral("/GetUtcTime"));
    if (!time) {
        co_return time.failure();
    }
    co_return textOf(time.value(), QLatin1StringView("ResponseTransmissionTime"));
}

QString JellyfinService::songFields() const
{
    return QStringLiteral("Genres,DateCreated");
}

QString JellyfinService::tokenParameter() const
{
    return QStringLiteral("ApiKey");
}

MusicService::Answer<QJsonObject> JellyfinService::signIn(QString address, QString name, QString password)
{
    // A server knows one sign-in of a person per device, and a new one ends
    // the one before: two copies of the app must not share a device.
    const QString device = QUuid::createUuid().toString(QUuid::Id128);
    ServiceRequest request;
    request.method = HttpMethod::Post;
    request.url = address + QStringLiteral("/Users/AuthenticateByName");
    request.headers = {{QByteArrayLiteral("Authorization"), authorization(device)},
                       {QByteArrayLiteral("Content-Type"), QByteArrayLiteral("application/json")}};
    request.body = toJson({{QStringLiteral("Username"), name}, {QStringLiteral("Pw"), password}});
    const Result<QJsonObject> answer = co_await askObject(m_transport, std::move(request));
    if (!answer) {
        co_return answer.failure();
    }
    const QString token = textOf(answer.value(), QLatin1StringView("AccessToken"));
    const QString user = textOf(answer.value().value(QLatin1StringView("User")).toObject(), Id);
    if (token.isEmpty() || user.isEmpty()) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the sign-in answer names nobody"));
    }
    co_return QJsonObject{{UserKey, user}, {TokenKey, token}, {DeviceKey, device}};
}

MusicService::Answer<ServiceUser> JellyfinService::user(ServiceAccess access)
{
    const Result<QJsonObject> answer = co_await read(access, QStringLiteral("/Users/Me"));
    if (!answer) {
        co_return answer.failure();
    }
    co_return ServiceUser{.id = textOf(answer.value(), Id), .name = textOf(answer.value(), Name)};
}

QFuture<Result<void>> JellyfinService::signOut(ServiceAccess access)
{
    return tell(std::move(access), HttpMethod::Post, QStringLiteral("/Sessions/Logout"));
}

MusicService::Answer<QList<QJsonObject>> JellyfinService::everySong(ServiceAccess access, QString filter,
                                                                    QString fields)
{
    QList<QJsonObject> songs;
    while (true) {
        const Result<QJsonObject> page = co_await read(
            access, QStringLiteral("/Items?userId=%1&includeItemTypes=Audio&recursive=true&sortBy=DateCreated,SortName"
                                   "&sortOrder=Ascending&enableImageTypes=Primary&enableTotalRecordCount=false"
                                   "&fields=%2&startIndex=%3&limit=%4%5")
                        .arg(userOf(access), fields, QString::number(songs.size()), QString::number(SongsPerPage), filter));
        if (!page) {
            co_return page.failure();
        }
        const QList<QJsonObject> found = objectsOf(page.value().value(Items));
        songs += found;
        if (found.size() < SongsPerPage) {
            co_return songs;
        }
    }
}

MusicService::Answer<ServiceLibrary> JellyfinService::library(ServiceAccess access)
{
    const Result<QList<QJsonObject>> items =
        co_await everySong(access, QString(), songFields());
    if (!items) {
        co_return items.failure();
    }
    const Result<QList<ServicePlaylist>> lists = co_await playlists(access);
    if (!lists) {
        co_return lists.failure();
    }
    ServiceLibrary library;
    library.songs = co_await async::inBackground([found = items.value()]() { return songsOf(found); });
    library.playlists = lists.value();
    co_return library;
}

// "<the server's time>|<what follows likes and plays>": the server can say what
// was saved since a time, but leaves likes and plays out of that.
MusicService::Answer<QString> JellyfinService::libraryMark(ServiceAccess access, QString last)
{
    const QString songs = QStringLiteral("/Items?userId=%1&recursive=true&enableImages=false&includeItemTypes=Audio")
                              .arg(userOf(access));
    const Result<QString> now = co_await serverTime(access);
    const Result<QJsonObject> all = co_await read(access, songs + QStringLiteral("&limit=0"));
    const Result<QJsonObject> lists = co_await read(
        access, QStringLiteral("/Items?userId=%1&recursive=true&limit=0&includeItemTypes=Playlist").arg(userOf(access)));
    const Result<QJsonObject> liked = co_await read(access, songs + QStringLiteral("&filters=IsFavorite&sortBy=SortName"));
    const Result<QJsonObject> played =
        co_await read(access, songs + QStringLiteral("&sortBy=DatePlayed&sortOrder=Descending&limit=1&fields=") + songFields());
    if (!now || !all || !lists || !liked || !played) {
        co_return QString();
    }

    const auto countOf = [](const QJsonObject& answer) {
        return QString::number(answer.value(QLatin1StringView("TotalRecordCount")).toInt());
    };
    QStringList parts{countOf(all.value()), countOf(lists.value())};
    for (const QJsonObject& song : objectsOf(played.value().value(Items))) {
        const QJsonObject userData = song.value(QLatin1StringView("UserData")).toObject();
        parts += {textOf(song, Id), textOf(userData, QLatin1StringView("LastPlayedDate")),
                  textOf(userData, QLatin1StringView("PlayCount"))};
    }
    for (const QJsonObject& song : objectsOf(liked.value().value(Items))) {
        parts.append(textOf(song, Id));
    }
    const QString follows = markOf(parts);
    const QString since = last.section(QLatin1Char('|'), 0, 0);
    if (now.value().isEmpty()) {
        co_return QString();
    }
    if (!since.isEmpty() && last.section(QLatin1Char('|'), 1) == follows) {
        const Result<QJsonObject> saved = co_await read(
            access, QStringLiteral("/Items?userId=%1&recursive=true&limit=0&includeItemTypes=Audio,Playlist"
                                   "&minDateLastSaved=%2")
                        .arg(userOf(access), encoded(since)));
        if (saved && countOf(saved.value()) == QLatin1StringView("0")) {
            co_return last;
        }
    }
    co_return now.value() + QLatin1Char('|') + follows;
}

MusicService::Answer<QList<ServicePlaylist>> JellyfinService::playlists(ServiceAccess access)
{
    const Result<QJsonObject> lists = co_await read(
        access, QStringLiteral("/Items?userId=%1&includeItemTypes=Playlist&recursive=true&fields=Overview,DateCreated,"
                               "DateLastMediaAdded,DateModified")
                    .arg(userOf(access)));
    if (!lists) {
        co_return lists.failure();
    }
    QList<ServicePlaylist> playlists;
    for (const QJsonObject& item : objectsOf(lists.value().value(Items))) {
        if (textOf(item, QLatin1StringView("MediaType")) == QLatin1StringView("Video")) {
            continue;
        }
        ServicePlaylist playlist{.id = textOf(item, Id),
                                 .name = textOf(item, Name),
                                 .description = textOf(item, QLatin1StringView("Overview")),
                                 .updatedAt = lastChangeOf(item),
                                 .songIds = {}};
        const Result<QJsonObject> songs = co_await read(
            access, QStringLiteral("/Playlists/%1/Items?userId=%2&enableImages=false").arg(playlist.id, userOf(access)));
        if (!songs) {
            co_return songs.failure();
        }
        for (const QJsonObject& song : objectsOf(songs.value().value(Items))) {
            playlist.songIds.append(textOf(song, Id));
        }
        playlists.append(playlist);
    }
    co_return playlists;
}

// These addresses are as old as the API and still answered; their newer names
// are missing before 10.9.
QFuture<Result<void>> JellyfinService::setLiked(ServiceAccess access, QString songId, bool liked)
{
    const QString path = QStringLiteral("/Users/%1/FavoriteItems/%2").arg(userOf(access), encoded(songId));
    return tell(access, liked ? HttpMethod::Post : HttpMethod::Delete, path);
}

QFuture<Result<void>> JellyfinService::recordPlay(ServiceAccess access, ServicePlay play)
{
    QJsonObject report{{QStringLiteral("ItemId"), play.songId}};
    const Result<void> started =
        co_await tell(access, HttpMethod::Post, QStringLiteral("/Sessions/Playing"), report);
    if (!started) {
        co_return started;
    }
    report.insert(QStringLiteral("PositionTicks"), std::floor(std::max(0.0, play.positionSeconds) * TicksPerSecond));
    co_return co_await tell(access, HttpMethod::Post, QStringLiteral("/Sessions/Playing/Stopped"), report);
}

QFuture<Result<void>> JellyfinService::clearHistory(ServiceAccess access)
{
    const Result<QList<QJsonObject>> played =
        co_await everySong(access, QStringLiteral("&filters=IsPlayed"), QString());
    if (!played) {
        co_return played.failure();
    }
    for (const QJsonObject& song : played.value()) {
        const Result<void> forgotten =
            co_await tell(access, HttpMethod::Delete,
                          QStringLiteral("/Users/%1/PlayedItems/%2").arg(userOf(access), textOf(song, Id)));
        if (!forgotten) {
            co_return forgotten;
        }
    }
    co_return Result<void>::success();
}

MusicService::Answer<QString> JellyfinService::createPlaylist(ServiceAccess access, QString name,
                                                              [[maybe_unused]] QString description,
                                                              QStringList songIds)
{
    const QJsonObject playlist{{QStringLiteral("Name"), name},
                               {QStringLiteral("Ids"), QJsonArray::fromStringList(songIds)},
                               {QStringLiteral("UserId"), textOf(access.session, UserKey)},
                               {QStringLiteral("MediaType"), QStringLiteral("Audio")}};
    const Result<net::HttpResponse> answer =
        co_await call(access, HttpMethod::Post, QStringLiteral("/Playlists"), playlist);
    if (!answer) {
        co_return answer.failure();
    }
    const QString id = textOf(objectFrom(answer.value().body), Id);
    if (id.isEmpty()) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the new playlist has no id"));
    }
    co_return id;
}

QFuture<Result<void>> JellyfinService::changePlaylist(ServiceAccess access, QString playlistId, PlaylistChange change)
{
    QJsonObject body;
    if (change.name) {
        body.insert(QStringLiteral("Name"), *change.name);
    }
    if (change.songIds) {
        body.insert(QStringLiteral("Ids"), QJsonArray::fromStringList(*change.songIds));
    }
    // A description is all there is to change, and playlists have none there.
    if (body.isEmpty()) {
        return succeeded();
    }
    return tell(access, HttpMethod::Post, QStringLiteral("/Playlists/") + encoded(playlistId), body);
}

QFuture<Result<void>> JellyfinService::deletePlaylist(ServiceAccess access, QString playlistId)
{
    return tell(access, HttpMethod::Delete, QStringLiteral("/Items/") + encoded(playlistId));
}

QFuture<Result<void>> JellyfinService::addToPlaylist(ServiceAccess access, QString playlistId, QString songId)
{
    return tell(access, HttpMethod::Post,
                QStringLiteral("/Playlists/%1/Items?ids=%2&userId=%3")
                    .arg(encoded(playlistId), encoded(songId), userOf(access)));
}

QFuture<Result<void>> JellyfinService::removeFromPlaylist(ServiceAccess access, QString playlistId, QString songId)
{
    const Result<QJsonObject> songs = co_await read(
        access,
        QStringLiteral("/Playlists/%1/Items?userId=%2&enableImages=false").arg(encoded(playlistId), userOf(access)));
    if (!songs) {
        co_return songs.failure();
    }
    // An entry of a playlist has an id of its own.
    QStringList entries;
    for (const QJsonObject& song : objectsOf(songs.value().value(Items))) {
        if (textOf(song, Id) == songId) {
            entries.append(encoded(textOf(song, QLatin1StringView("PlaylistItemId"))));
        }
    }
    if (entries.isEmpty()) {
        co_return Result<void>::success();
    }
    co_return co_await tell(access, HttpMethod::Delete,
                            QStringLiteral("/Playlists/%1/Items?entryIds=%2")
                                .arg(encoded(playlistId), entries.join(QLatin1Char(','))));
}

MusicService::Answer<ServiceStream> JellyfinService::stream(ServiceAccess access, QString songId)
{
    const Result<QJsonObject> found = co_await read(
        access, QStringLiteral("/Items?userId=%1&ids=%2&fields=MediaSources").arg(userOf(access), encoded(songId)));
    if (!found) {
        co_return found.failure();
    }
    const QList<QJsonObject> songs = objectsOf(found.value().value(Items));
    if (songs.isEmpty()) {
        co_return Failure::of(FailureKind::NotFound, QStringLiteral("the server no longer has this song"));
    }
    ServiceStream stream = streamOf(songs.first());
    const bool isAsStored = playsFromTheWebAsItIs(textOf(songs.first(), QLatin1StringView("Container")));
    if (!isAsStored) {
        stream.codec = QStringLiteral("flac");
        stream.bitrate = 0;
    }
    stream.url = access.address + QStringLiteral("/Audio/") + encoded(songId)
        + (isAsStored ? QStringLiteral("/stream?static=true") : QStringLiteral("/stream.flac?audioCodec=flac"))
        + QStringLiteral("&%1=").arg(tokenParameter()) + encoded(textOf(access.session, TokenKey));
    co_return stream;
}

MusicService::Answer<QByteArray> JellyfinService::cover(ServiceAccess access, QString coverId)
{
    ServiceRequest request;
    request.url = access.address + QStringLiteral("/Items/%1/Images/Primary?maxWidth=1200&quality=90").arg(encoded(coverId));
    request.headers = {{QByteArrayLiteral("Authorization"),
                        authorization(textOf(access.session, DeviceKey), textOf(access.session, TokenKey))}};
    request.maxBytes = LargestCover;
    const Result<net::HttpResponse> answer = co_await send(m_transport, std::move(request));
    if (!answer) {
        co_return answer.failure();
    }
    co_return answer.value().body;
}

MusicService::Answer<ServiceLyrics> JellyfinService::lyrics(ServiceAccess access, QString songId)
{
    const Result<QJsonObject> answer =
        co_await read(access, QStringLiteral("/Audio/%1/Lyrics").arg(encoded(songId)));
    if (!answer) {
        // Also what a server before 10.9 says, which has no lyrics at all.
        if (answer.failure().kind == FailureKind::NotFound) {
            co_return ServiceLyrics();
        }
        co_return answer.failure();
    }
    ServiceLyrics lyrics;
    QStringList plain;
    for (const QJsonObject& line : objectsOf(answer.value().value(QLatin1StringView("Lyrics")))) {
        const QString text = textOf(line, QLatin1StringView("Text"));
        plain.append(text);
        const QJsonValue start = line.value(QLatin1StringView("Start"));
        if (start.isDouble()) {
            lyrics.synced.append({static_cast<qint64>(start.toDouble() / TicksPerMillisecond), text});
        }
    }
    lyrics.plain = plain.join(QLatin1Char('\n'));
    co_return lyrics;
}

MusicService::Answer<QList<ServiceSong>> JellyfinService::related(ServiceAccess access, QString songId)
{
    // The mix begins with the song itself.
    const Result<QJsonObject> mix = co_await read(
        access, QStringLiteral("/Items/%1/InstantMix?userId=%2&limit=%3&fields=%4")
                    .arg(encoded(songId), userOf(access), QString::number(RelatedSongs + 1), songFields()));
    if (!mix) {
        co_return mix.failure();
    }
    QList<ServiceSong> songs = songsOf(objectsOf(mix.value().value(Items)));
    songs.removeIf([&songId](const ServiceSong& song) { return song.id == songId; });
    co_return songs;
}

} // namespace lmp::core::account::services
