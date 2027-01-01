#include "core/account/services/EmbyService.h"

#include "core/account/services/ServiceHttp.h"
#include "core/async/Coroutine.h"

#include <QDateTime>
#include <QLatin1StringView>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <utility>

namespace lmp::core::account::services {

namespace {

using net::HttpMethod;

constexpr QLatin1StringView Id{"Id"};
constexpr QLatin1StringView Items{"Items"};
constexpr QLatin1StringView UserKey{"user"};

// The server takes the songs of a playlist in the address, which has to stay short.
constexpr qsizetype SongsPerRequest = 100;
constexpr double TicksPerSecond = 10'000'000.0;
constexpr double TicksPerMillisecond = 10'000.0;

[[nodiscard]] QString encoded(const QString& value)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(value));
}

[[nodiscard]] QString userOf(const ServiceAccess& access)
{
    return encoded(textOf(access.session, UserKey));
}

[[nodiscard]] QString listOf(const QStringList& ids)
{
    QStringList parts;
    parts.reserve(ids.size());
    for (const QString& id : ids) {
        parts.append(encoded(id));
    }
    return parts.join(QLatin1Char(','));
}

// Lyrics are kept as the subtitles of a song. Empty when it has none.
[[nodiscard]] QString lyricsPathOf(const QJsonObject& song)
{
    const QList<QJsonObject> files = objectsOf(song.value(QLatin1StringView("MediaSources")));
    if (files.isEmpty()) {
        return {};
    }
    for (const QJsonObject& part : objectsOf(files.first().value(QLatin1StringView("MediaStreams")))) {
        if (textOf(part, QLatin1StringView("Type")) == QLatin1StringView("Subtitle")) {
            return QStringLiteral("/Items/%1/%2/Subtitles/%3/Stream.js")
                .arg(encoded(textOf(song, Id)), encoded(textOf(files.first(), Id)),
                     encoded(textOf(part, QLatin1StringView("Index"))));
        }
    }
    return {};
}

[[nodiscard]] ServiceLyrics lyricsOf(const QJsonObject& answer)
{
    ServiceLyrics lyrics;
    QStringList plain;
    for (const QJsonObject& line : objectsOf(answer.value(QLatin1StringView("TrackEvents")))) {
        const QString text = textOf(line, QLatin1StringView("Text"));
        plain.append(text);
        const QJsonValue start = line.value(QLatin1StringView("StartPositionTicks"));
        if (start.isDouble()) {
            lyrics.synced.append({static_cast<qint64>(start.toDouble() / TicksPerMillisecond), text});
        }
    }
    lyrics.plain = plain.join(QLatin1Char('\n'));
    return lyrics;
}

} // namespace

MusicService::Answer<AccountServer> EmbyService::describe(AccountServerAddress address)
{
    address = withoutWebPage(std::move(address));
    const Result<QJsonObject> info = co_await publicInfo(address);
    if (!info) {
        co_return info.failure();
    }
    // Only its successors say which product they are.
    const bool isEmby = textOf(info.value(), QLatin1StringView("ProductName")).isEmpty()
        && !textOf(info.value(), QLatin1StringView("Version")).isEmpty() && !textOf(info.value(), Id).isEmpty();
    if (!isEmby) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("not an Emby server"));
    }
    co_return serverAt(address, AccountServerKind::Emby, info.value(), QStringLiteral("Emby"));
}

MusicService::Answer<ServiceUser> EmbyService::user(ServiceAccess access)
{
    const Result<QJsonObject> answer = co_await read(access, QStringLiteral("/Users/") + userOf(access));
    if (!answer) {
        co_return answer.failure();
    }
    co_return ServiceUser{.id = textOf(answer.value(), Id),
                          .name = textOf(answer.value(), QLatin1StringView("Name"))};
}

MusicService::Answer<QString> EmbyService::serverTime(ServiceAccess access)
{
    const Result<net::HttpResponse> answer =
        co_await call(std::move(access), HttpMethod::Get, QStringLiteral("/System/Info/Public"));
    if (!answer) {
        co_return answer.failure();
    }
    // "Fri, 01 Jan 2027 18:23:40 GMT"
    QString date = QString::fromLatin1(answer.value().header("Date"));
    date.replace(QLatin1StringView("GMT"), QLatin1StringView("+0000"));
    const QDateTime time = QDateTime::fromString(date, Qt::RFC2822Date);
    co_return time.isValid() ? time.toUTC().toString(Qt::ISODate) : QString();
}

// Without these names every song counts as never played.
QString EmbyService::songFields() const
{
    return QStringLiteral("Genres,DateCreated,UserDataPlayCount,UserDataLastPlayedDate");
}

QString EmbyService::tokenParameter() const
{
    return QStringLiteral("api_key");
}

// A play counts only when its start and its end name the same session.
QFuture<Result<void>> EmbyService::recordPlay(ServiceAccess access, ServicePlay play)
{
    QJsonObject report{{QStringLiteral("ItemId"), play.songId},
                       {QStringLiteral("PlaySessionId"), QUuid::createUuid().toString(QUuid::Id128)}};
    const Result<void> started = co_await tell(access, HttpMethod::Post, QStringLiteral("/Sessions/Playing"), report);
    if (!started) {
        co_return started;
    }
    report.insert(QStringLiteral("PositionTicks"), std::floor(std::max(0.0, play.positionSeconds) * TicksPerSecond));
    co_return co_await tell(access, HttpMethod::Post, QStringLiteral("/Sessions/Playing/Stopped"), report);
}

MusicService::Answer<QString> EmbyService::createPlaylist(ServiceAccess access, QString name, QString description,
                                                          QStringList songIds)
{
    const Result<net::HttpResponse> answer = co_await call(
        access, HttpMethod::Post,
        QStringLiteral("/Playlists?Name=%1&UserId=%2&MediaType=Audio").arg(encoded(name), userOf(access)));
    if (!answer) {
        co_return answer.failure();
    }
    const QString id = textOf(objectFrom(answer.value().body), Id);
    if (id.isEmpty()) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the new playlist has no id"));
    }
    const Result<void> filled = co_await appendSongs(access, id, std::move(songIds));
    if (!filled) {
        co_return filled.failure();
    }
    if (!description.isEmpty()) {
        const Result<void> described =
            co_await describePlaylist(access, id, {.name = {}, .description = description, .songIds = {}});
        if (!described) {
            co_return described.failure();
        }
    }
    co_return id;
}

QFuture<Result<void>> EmbyService::changePlaylist(ServiceAccess access, QString playlistId, PlaylistChange change)
{
    if (change.name || change.description) {
        const Result<void> described = co_await describePlaylist(access, playlistId, change);
        if (!described) {
            co_return described;
        }
    }
    if (!change.songIds) {
        co_return Result<void>::success();
    }
    co_return co_await replaceSongs(std::move(access), std::move(playlistId), *change.songIds);
}

// The server only takes an item back whole.
QFuture<Result<void>> EmbyService::describePlaylist(ServiceAccess access, QString playlistId, PlaylistChange change)
{
    const Result<QJsonObject> current =
        co_await read(access, QStringLiteral("/Users/%1/Items/%2").arg(userOf(access), encoded(playlistId)));
    if (!current) {
        co_return current.failure();
    }
    QJsonObject playlist = current.value();
    if (change.name) {
        playlist.insert(QStringLiteral("Name"), *change.name);
    }
    if (change.description) {
        playlist.insert(QStringLiteral("Overview"), *change.description);
    }
    co_return co_await tell(access, HttpMethod::Post, QStringLiteral("/Items/") + encoded(playlistId), playlist);
}

// The new songs go in before the old ones leave: a lost connection in between
// leaves songs twice, never none.
QFuture<Result<void>> EmbyService::replaceSongs(ServiceAccess access, QString playlistId, QStringList songIds)
{
    const Result<QJsonObject> songs = co_await read(
        access,
        QStringLiteral("/Playlists/%1/Items?userId=%2&enableImages=false").arg(encoded(playlistId), userOf(access)));
    if (!songs) {
        co_return songs.failure();
    }
    QStringList oldEntries;
    for (const QJsonObject& song : objectsOf(songs.value().value(Items))) {
        oldEntries.append(textOf(song, QLatin1StringView("PlaylistItemId")));
    }
    const Result<void> added = co_await appendSongs(access, playlistId, std::move(songIds));
    if (!added) {
        co_return added;
    }
    for (qsizetype start = 0; start < oldEntries.size(); start += SongsPerRequest) {
        const Result<void> removed =
            co_await tell(access, HttpMethod::Delete,
                          QStringLiteral("/Playlists/%1/Items?entryIds=%2")
                              .arg(encoded(playlistId), listOf(oldEntries.mid(start, SongsPerRequest))));
        if (!removed) {
            co_return removed;
        }
    }
    co_return Result<void>::success();
}

QFuture<Result<void>> EmbyService::appendSongs(ServiceAccess access, QString playlistId, QStringList songIds)
{
    for (qsizetype start = 0; start < songIds.size(); start += SongsPerRequest) {
        const Result<void> added =
            co_await tell(access, HttpMethod::Post,
                          QStringLiteral("/Playlists/%1/Items?userId=%2&ids=%3")
                              .arg(encoded(playlistId), userOf(access), listOf(songIds.mid(start, SongsPerRequest))));
        if (!added) {
            co_return added;
        }
    }
    co_return Result<void>::success();
}

MusicService::Answer<ServiceLyrics> EmbyService::lyrics(ServiceAccess access, QString songId)
{
    const Result<QJsonObject> found = co_await read(
        access, QStringLiteral("/Items?userId=%1&ids=%2&fields=MediaSources").arg(userOf(access), encoded(songId)));
    if (!found) {
        co_return found.failure();
    }
    const QList<QJsonObject> songs = objectsOf(found.value().value(Items));
    const QString path = songs.isEmpty() ? QString() : lyricsPathOf(songs.first());
    if (path.isEmpty()) {
        co_return ServiceLyrics();
    }
    const Result<QJsonObject> answer = co_await read(access, path);
    if (!answer) {
        co_return answer.failure();
    }
    co_return lyricsOf(answer.value());
}

} // namespace lmp::core::account::services
