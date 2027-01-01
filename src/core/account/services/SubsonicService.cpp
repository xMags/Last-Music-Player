#include "core/account/services/SubsonicService.h"

#include "core/account/services/ServiceAnswers.h"
#include "core/async/Coroutine.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QLatin1StringView>
#include <QSet>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <utility>

namespace lmp::core::account::services {

namespace {

constexpr QLatin1StringView Id{"id"};
constexpr QLatin1StringView Song{"song"};
constexpr QLatin1StringView Entry{"entry"};
constexpr QLatin1StringView PlaylistId{"playlistId"};
constexpr QLatin1StringView SongId{"songId"};

// What a session keeps: a name with the salted hash, or an API key.
constexpr QLatin1StringView UserKey{"user"};
constexpr QLatin1StringView HashKey{"token"};
constexpr QLatin1StringView SaltKey{"salt"};
constexpr QLatin1StringView ApiKey{"key"};

// The oldest protocol with the hashed sign-in. A server refuses a newer one than
// its own, and the calls that came later do not depend on it.
constexpr QLatin1StringView ProtocolVersion{"1.13.0"};

constexpr int SongsPerPage = 500;
constexpr int AlbumsPerPage = 500;
constexpr int RelatedSongs = 25;
// Songs named in one address, which servers and proxies cut at some length.
constexpr qsizetype SongsPerRequest = 100;
constexpr qint64 LargestCover = 12LL * 1024 * 1024;
// Enough of a song to say what it holds, and how long the song waits for it.
constexpr qint64 SongHeaderBytes = 32LL * 1024;
constexpr std::chrono::seconds SongHeaderTimeout{5};

// The numbers a server names a failure by.
enum class SubsonicError : int {
    WrongSignIn = 40,
    NoHashedSignIn = 41,
    NoSuchSignIn = 42,
    SignInConflict = 43,
    WrongApiKey = 44,
    NotAllowed = 50,
    TrialOver = 60,
    NotFound = 70,
};

[[nodiscard]] Failure failureOf(const QJsonObject& error)
{
    const int code = error.value(QLatin1StringView("code")).toInt();
    const QString detail = QStringLiteral("subsonic error %1").arg(code);
    switch (static_cast<SubsonicError>(code)) {
    case SubsonicError::WrongSignIn:
    case SubsonicError::NoHashedSignIn:
    case SubsonicError::NoSuchSignIn:
    case SubsonicError::SignInConflict:
    case SubsonicError::WrongApiKey:
        return Failure::of(FailureKind::Unauthorized, detail, 401);
    case SubsonicError::NotAllowed:
        // Not 403: that would sign the account out, and only this one thing is refused.
        return Failure::of(FailureKind::NotAvailable, detail);
    case SubsonicError::TrialOver:
        return Failure::of(FailureKind::Unknown, TrialEnded);
    case SubsonicError::NotFound:
        return Failure::of(FailureKind::NotFound, detail, 404);
    }
    return Failure::of(FailureKind::Unknown, detail);
}

void addSignIn(Query& query, const QJsonObject& session)
{
    const QString key = textOf(session, ApiKey);
    if (!key.isEmpty()) {
        query.add(QLatin1StringView("apiKey"), key);
    } else if (!session.isEmpty()) {
        query.add(QLatin1StringView("u"), textOf(session, UserKey))
            .add(QLatin1StringView("t"), textOf(session, HashKey))
            .add(QLatin1StringView("s"), textOf(session, SaltKey));
    }
    query.add(QLatin1StringView("v"), QString(ProtocolVersion))
        .add(QLatin1StringView("c"), QStringLiteral("LastMusicPlayer"))
        .add(QLatin1StringView("f"), QStringLiteral("json"));
}

[[nodiscard]] QString addressOf(const ServiceAccess& access, const QString& view, Query query)
{
    addSignIn(query, access.session);
    return access.address + QStringLiteral("/rest/") + view + QStringLiteral(".view?") + query.text();
}

[[nodiscard]] ServiceSong songOf(const QJsonObject& item)
{
    ServiceSong song;
    song.id = textOf(item, Id);
    song.title = textOf(item, QLatin1StringView("title"));
    const QString shownArtist = textOf(item, QLatin1StringView("displayArtist"));
    song.artist = shownArtist.isEmpty() ? textOf(item, QLatin1StringView("artist")) : shownArtist;
    song.album = textOf(item, QLatin1StringView("album"));
    song.albumId = textOf(item, QLatin1StringView("albumId"));
    song.artistId = textOf(item, QLatin1StringView("artistId"));
    song.genre = textOf(item, QLatin1StringView("genre"));
    song.coverId = textOf(item, QLatin1StringView("coverArt"));
    song.durationSeconds = item.value(QLatin1StringView("duration")).toDouble();
    song.addedAt = timeOf(item, QLatin1StringView("created"));
    song.lastPlayedAt = timeOf(item, QLatin1StringView("played"));
    song.playCount = std::max(0, item.value(QLatin1StringView("playCount")).toInt());
    song.liked = item.contains(QLatin1StringView("starred"));
    return song;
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

[[nodiscard]] bool isMp4(const QString& fileType)
{
    return fileType == QLatin1StringView("m4a") || fileType == QLatin1StringView("mp4");
}

[[nodiscard]] QString codecOf(const QString& fileType)
{
    if (fileType == QLatin1StringView("wav")) {
        return QStringLiteral("pcm");
    }
    if (fileType == QLatin1StringView("ogg") || fileType == QLatin1StringView("oga")) {
        return QStringLiteral("vorbis");
    }
    return fileType;
}

[[nodiscard]] ServiceStream streamOf(const QJsonObject& song, const QString& fileType)
{
    ServiceStream stream;
    stream.bitDepth = song.value(QLatin1StringView("bitDepth")).toInt();
    stream.sampleRate = song.value(QLatin1StringView("samplingRate")).toInt();
    stream.bitrate = song.value(QLatin1StringView("bitRate")).toInt() * 1000;
    stream.codec = codecOf(fileType);
    return stream;
}

} // namespace

MusicService::Answer<QJsonObject> SubsonicService::ask(ServiceAccess access, QString view, Query query)
{
    ServiceRequest request;
    request.url = addressOf(access, view, std::move(query));
    const Result<QJsonObject> answer = co_await askObject(m_transport, std::move(request));
    if (!answer) {
        co_return answer.failure();
    }
    const QJsonObject response = answer.value().value(QLatin1StringView("subsonic-response")).toObject();
    if (response.isEmpty()) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("not a Subsonic answer"));
    }
    if (textOf(response, QLatin1StringView("status")) != QLatin1StringView("ok")) {
        co_return failureOf(response.value(QLatin1StringView("error")).toObject());
    }
    co_return response;
}

QFuture<Result<void>> SubsonicService::tell(ServiceAccess access, QString view, Query query)
{
    const Result<QJsonObject> answer = co_await ask(std::move(access), std::move(view), std::move(query));
    co_return answer ? Result<void>::success() : Result<void>(answer.failure());
}

MusicService::Answer<AccountServer> SubsonicService::describe(AccountServerAddress address)
{
    // Nobody is signed in yet, so a server refuses this, and says what it is
    // in the refusal.
    ServiceRequest request;
    request.url = addressOf({.address = address.origin + address.path, .session = {}}, QStringLiteral("ping"), {});
    const Result<QJsonObject> answer = co_await askObject(m_transport, std::move(request));
    if (!answer) {
        co_return answer.failure();
    }
    const QJsonObject response = answer.value().value(QLatin1StringView("subsonic-response")).toObject();
    if (textOf(response, QLatin1StringView("version")).isEmpty()) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("not a Subsonic server"));
    }
    QString type = textOf(response, QLatin1StringView("type"));
    if (!type.isEmpty()) {
        type[0] = type[0].toUpper();
    }
    AccountServer server;
    server.kind = AccountServerKind::Subsonic;
    server.origin = address.origin;
    server.path = address.path;
    server.name = accountServerName(type, QStringLiteral("Subsonic"));
    server.passwordSignIn = true;
    server.features = {features::Lyrics, features::Related, features::DirectFiles, features::LastingHistory};
    co_return server;
}

MusicService::Answer<QJsonObject> SubsonicService::signIn(QString address, QString name, QString password)
{
    if (name.isEmpty()) {
        const QJsonObject withKey{{ApiKey, password}};
        const Result<QJsonObject> owner =
            co_await ask({.address = address, .session = withKey}, QStringLiteral("tokenInfo"));
        if (!owner) {
            co_return owner.failure();
        }
        const QJsonObject info = owner.value().value(QLatin1StringView("tokenInfo")).toObject();
        co_return QJsonObject{{ApiKey, password}, {UserKey, textOf(info, QLatin1StringView("username"))}};
    }
    const QString salt = QUuid::createUuid().toString(QUuid::Id128);
    const QByteArray hash = QCryptographicHash::hash((password + salt).toUtf8(), QCryptographicHash::Md5).toHex();
    const QJsonObject session{{UserKey, name}, {HashKey, QString::fromLatin1(hash)}, {SaltKey, salt}};
    const Result<QJsonObject> answer =
        co_await ask({.address = address, .session = session}, QStringLiteral("ping"));
    if (!answer) {
        const Failure refusal = answer.failure();
        if (refusal.kind == FailureKind::Unauthorized && co_await takesKeys(address)) {
            co_return Failure::of(FailureKind::Unauthorized, KeyOffered, refusal.httpStatus);
        }
        co_return refusal;
    }
    co_return session;
}

// A server that stores passwords safely can't check the hashed sign-in. It calls
// the right password wrong, and only its list of extensions tells why.
QFuture<bool> SubsonicService::takesKeys(QString address)
{
    const Result<QJsonObject> answer =
        co_await ask({.address = address, .session = {}}, QStringLiteral("getOpenSubsonicExtensions"));
    if (!answer) {
        co_return false;
    }
    const QList<QJsonObject> extensions = objectsOf(answer.value().value(QLatin1StringView("openSubsonicExtensions")));
    co_return std::any_of(extensions.cbegin(), extensions.cend(), [](const QJsonObject& extension) {
        return textOf(extension, QLatin1StringView("name")) == QLatin1StringView("apiKeyAuthentication");
    });
}

MusicService::Answer<ServiceUser> SubsonicService::user(ServiceAccess access)
{
    const Result<QJsonObject> answer = co_await ask(access, QStringLiteral("ping"));
    if (!answer) {
        co_return answer.failure();
    }
    // A person is known by the name alone, and an id holds no spaces.
    const QString name = textOf(access.session, UserKey);
    co_return ServiceUser{.id = QString::fromLatin1(QUrl::toPercentEncoding(name.toLower())), .name = name};
}

QFuture<Result<void>> SubsonicService::signOut([[maybe_unused]] ServiceAccess access)
{
    return succeeded();
}

MusicService::Answer<QList<QJsonObject>> SubsonicService::everySong(ServiceAccess access)
{
    QList<QJsonObject> songs;
    while (true) {
        Query query;
        query.add(QLatin1StringView("query"), QString())
            .add(QLatin1StringView("artistCount"), QStringLiteral("0"))
            .add(QLatin1StringView("albumCount"), QStringLiteral("0"))
            .add(QLatin1StringView("songCount"), QString::number(SongsPerPage))
            .add(QLatin1StringView("songOffset"), QString::number(songs.size()));
        const Result<QJsonObject> page = co_await ask(access, QStringLiteral("search3"), query);
        if (!page) {
            co_return page.failure();
        }
        const QList<QJsonObject> found =
            objectsOf(page.value().value(QLatin1StringView("searchResult3")).toObject().value(Song));
        songs += found;
        if (found.size() < SongsPerPage) {
            break;
        }
    }
    if (songs.isEmpty()) {
        // Older servers find nothing for an empty search.
        co_return co_await songsAlbumByAlbum(access);
    }
    co_return songs;
}

MusicService::Answer<QList<QJsonObject>> SubsonicService::songsAlbumByAlbum(ServiceAccess access)
{
    QStringList albums;
    qsizetype foundOnPage = AlbumsPerPage;
    while (foundOnPage == AlbumsPerPage) {
        Query query;
        query.add(QLatin1StringView("type"), QStringLiteral("alphabeticalByName"))
            .add(QLatin1StringView("size"), QString::number(AlbumsPerPage))
            .add(QLatin1StringView("offset"), QString::number(albums.size()));
        const Result<QJsonObject> page = co_await ask(access, QStringLiteral("getAlbumList2"), query);
        if (!page) {
            co_return page.failure();
        }
        const QList<QJsonObject> found =
            objectsOf(page.value().value(QLatin1StringView("albumList2")).toObject().value(QLatin1StringView("album")));
        for (const QJsonObject& album : found) {
            albums.append(textOf(album, Id));
        }
        foundOnPage = found.size();
    }
    QList<QJsonObject> songs;
    for (const QString& album : std::as_const(albums)) {
        Query query;
        query.add(Id, album);
        const Result<QJsonObject> answer = co_await ask(access, QStringLiteral("getAlbum"), query);
        if (!answer) {
            co_return answer.failure();
        }
        songs += objectsOf(answer.value().value(QLatin1StringView("album")).toObject().value(Song));
    }
    co_return songs;
}

MusicService::Answer<ServiceLibrary> SubsonicService::library(ServiceAccess access)
{
    const Result<QList<QJsonObject>> items = co_await everySong(access);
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

MusicService::Answer<QString> SubsonicService::libraryMark(ServiceAccess access, [[maybe_unused]] QString last)
{
    const Result<QJsonObject> scan = co_await ask(access, QStringLiteral("getScanStatus"));
    const QJsonObject status =
        scan ? scan.value().value(QLatin1StringView("scanStatus")).toObject() : QJsonObject();
    // Without it, a changed file would go unnoticed.
    const QString scannedAt = textOf(status, QLatin1StringView("lastScan"));
    if (scannedAt.isEmpty() || status.value(QLatin1StringView("scanning")).toBool()) {
        co_return QString();
    }
    Query newest;
    newest.add(QLatin1StringView("type"), QStringLiteral("recent")).add(QLatin1StringView("size"), QStringLiteral("1"));
    const Result<QJsonObject> played = co_await ask(access, QStringLiteral("getAlbumList2"), newest);
    const Result<QJsonObject> liked = co_await ask(access, QStringLiteral("getStarred2"));
    const Result<QJsonObject> lists = co_await ask(access, QStringLiteral("getPlaylists"));
    if (!played || !liked || !lists) {
        co_return QString();
    }

    QStringList parts{scannedAt, textOf(status, QLatin1StringView("count"))};
    const auto add = [&parts](const QJsonObject& answer, QLatin1StringView list, QLatin1StringView entry,
                              std::initializer_list<QLatin1StringView> fields) {
        for (const QJsonObject& item : objectsOf(answer.value(list).toObject().value(entry))) {
            for (const QLatin1StringView field : fields) {
                parts.append(textOf(item, field));
            }
        }
    };
    add(played.value(), QLatin1StringView("albumList2"), QLatin1StringView("album"),
        {Id, QLatin1StringView("played"), QLatin1StringView("playCount")});
    add(liked.value(), QLatin1StringView("starred2"), Song, {Id});
    add(lists.value(), QLatin1StringView("playlists"), QLatin1StringView("playlist"),
        {Id, QLatin1StringView("name"), QLatin1StringView("comment"), QLatin1StringView("changed"),
         QLatin1StringView("songCount")});
    co_return markOf(parts);
}

MusicService::Answer<QList<ServicePlaylist>> SubsonicService::playlists(ServiceAccess access)
{
    const Result<QJsonObject> lists = co_await ask(access, QStringLiteral("getPlaylists"));
    if (!lists) {
        co_return lists.failure();
    }
    QList<ServicePlaylist> playlists;
    const QJsonValue entries =
        lists.value().value(QLatin1StringView("playlists")).toObject().value(QLatin1StringView("playlist"));
    for (const QJsonObject& item : objectsOf(entries)) {
        ServicePlaylist playlist{.id = textOf(item, Id),
                                 .name = textOf(item, QLatin1StringView("name")),
                                 .description = textOf(item, QLatin1StringView("comment")),
                                 .updatedAt = timeOf(item, QLatin1StringView("changed")),
                                 .songIds = {}};
        const Result<QStringList> songs = co_await playlistSongs(access, playlist.id);
        if (!songs) {
            co_return songs.failure();
        }
        playlist.songIds = songs.value();
        playlists.append(playlist);
    }
    co_return playlists;
}

MusicService::Answer<QStringList> SubsonicService::playlistSongs(ServiceAccess access, QString playlistId)
{
    Query query;
    query.add(Id, playlistId);
    const Result<QJsonObject> answer = co_await ask(access, QStringLiteral("getPlaylist"), query);
    if (!answer) {
        co_return answer.failure();
    }
    QStringList songs;
    for (const QJsonObject& song :
         objectsOf(answer.value().value(QLatin1StringView("playlist")).toObject().value(Entry))) {
        songs.append(textOf(song, Id));
    }
    co_return songs;
}

QFuture<Result<void>> SubsonicService::setLiked(ServiceAccess access, QString songId, bool liked)
{
    Query query;
    query.add(Id, songId);
    return tell(access, liked ? QStringLiteral("star") : QStringLiteral("unstar"), query);
}

QFuture<Result<void>> SubsonicService::recordPlay(ServiceAccess access, ServicePlay play)
{
    Query query;
    query.add(Id, play.songId).add(QLatin1StringView("submission"), QStringLiteral("true"));
    const QDateTime playedAt = QDateTime::fromString(play.playedAt, Qt::ISODateWithMs);
    if (playedAt.isValid()) {
        query.add(QLatin1StringView("time"), QString::number(playedAt.toMSecsSinceEpoch()));
    }
    return tell(access, QStringLiteral("scrobble"), query);
}

QFuture<Result<void>> SubsonicService::clearHistory([[maybe_unused]] ServiceAccess access)
{
    return QtFuture::makeReadyValueFuture(
        Result<void>(Failure::of(FailureKind::NotAvailable, QStringLiteral("the service keeps its history"))));
}

MusicService::Answer<QString> SubsonicService::createPlaylist(ServiceAccess access, QString name, QString description,
                                                              QStringList songIds)
{
    Query query;
    query.add(QLatin1StringView("name"), name);
    for (const QString& song : songIds.first(std::min(SongsPerRequest, songIds.size()))) {
        query.add(SongId, song);
    }
    const Result<QJsonObject> created = co_await ask(access, QStringLiteral("createPlaylist"), query);
    if (!created) {
        co_return created.failure();
    }
    QString id = textOf(created.value().value(QLatin1StringView("playlist")).toObject(), Id);
    if (id.isEmpty()) {
        // Older servers make the playlist without saying which one it is.
        const Result<QString> newest = co_await newestPlaylistNamed(access, name);
        if (!newest) {
            co_return newest.failure();
        }
        id = newest.value();
    }
    const Result<void> added = co_await appendSongs(access, id, songIds.sliced(std::min(SongsPerRequest, songIds.size())));
    if (!added) {
        co_return added.failure();
    }
    if (!description.isEmpty()) {
        PlaylistChange change;
        change.description = description;
        const Result<void> described = co_await changePlaylist(access, id, change);
        if (!described) {
            co_return described.failure();
        }
    }
    co_return id;
}

MusicService::Answer<QString> SubsonicService::newestPlaylistNamed(ServiceAccess access, QString name)
{
    const Result<QJsonObject> lists = co_await ask(access, QStringLiteral("getPlaylists"));
    if (!lists) {
        co_return lists.failure();
    }
    const QJsonValue entries =
        lists.value().value(QLatin1StringView("playlists")).toObject().value(QLatin1StringView("playlist"));
    QString newestId;
    QString newestTime;
    for (const QJsonObject& item : objectsOf(entries)) {
        const QString madeAt = timeOf(item, QLatin1StringView("created"));
        if (textOf(item, QLatin1StringView("name")) == name && madeAt >= newestTime) {
            newestId = textOf(item, Id);
            newestTime = madeAt;
        }
    }
    if (newestId.isEmpty()) {
        co_return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the new playlist has no id"));
    }
    co_return newestId;
}

QFuture<Result<void>> SubsonicService::changePlaylist(ServiceAccess access, QString playlistId, PlaylistChange change)
{
    if (change.name || change.description) {
        Query query;
        query.add(PlaylistId, playlistId);
        if (change.name) {
            query.add(QLatin1StringView("name"), *change.name);
        }
        if (change.description) {
            query.add(QLatin1StringView("comment"), *change.description);
        }
        const Result<void> changed = co_await tell(access, QStringLiteral("updatePlaylist"), query);
        if (!changed) {
            co_return changed;
        }
    }
    if (change.songIds) {
        co_return co_await replaceSongs(access, playlistId, *change.songIds);
    }
    co_return Result<void>::success();
}

QFuture<Result<void>> SubsonicService::replaceSongs(ServiceAccess access, QString playlistId, QStringList songIds)
{
    if (songIds.isEmpty()) {
        // "Create" with no songs would leave the playlist as it was.
        const Result<QStringList> songs = co_await playlistSongs(access, playlistId);
        if (!songs) {
            co_return songs.failure();
        }
        // From the end, so the places still to come stay right.
        for (qsizetype end = songs.value().size(); end > 0; end -= SongsPerRequest) {
            Query query;
            query.add(PlaylistId, playlistId);
            for (qsizetype place = std::max<qsizetype>(0, end - SongsPerRequest); place < end; ++place) {
                query.add(QLatin1StringView("songIndexToRemove"), QString::number(place));
            }
            const Result<void> removed = co_await tell(access, QStringLiteral("updatePlaylist"), query);
            if (!removed) {
                co_return removed;
            }
        }
        co_return Result<void>::success();
    }
    Query query;
    query.add(PlaylistId, playlistId);
    for (const QString& song : songIds.first(std::min(SongsPerRequest, songIds.size()))) {
        query.add(SongId, song);
    }
    const Result<void> replaced = co_await tell(access, QStringLiteral("createPlaylist"), query);
    if (!replaced) {
        co_return replaced;
    }
    co_return co_await appendSongs(access, playlistId, songIds.sliced(std::min(SongsPerRequest, songIds.size())));
}

QFuture<Result<void>> SubsonicService::appendSongs(ServiceAccess access, QString playlistId, QStringList songIds)
{
    for (qsizetype start = 0; start < songIds.size(); start += SongsPerRequest) {
        Query query;
        query.add(PlaylistId, playlistId);
        for (const QString& song : songIds.sliced(start, std::min(SongsPerRequest, songIds.size() - start))) {
            query.add(QLatin1StringView("songIdToAdd"), song);
        }
        const Result<void> added = co_await tell(access, QStringLiteral("updatePlaylist"), query);
        if (!added) {
            co_return added;
        }
    }
    co_return Result<void>::success();
}

QFuture<Result<void>> SubsonicService::deletePlaylist(ServiceAccess access, QString playlistId)
{
    Query query;
    query.add(Id, playlistId);
    return tell(access, QStringLiteral("deletePlaylist"), query);
}

QFuture<Result<void>> SubsonicService::addToPlaylist(ServiceAccess access, QString playlistId, QString songId)
{
    const Result<QStringList> songs = co_await playlistSongs(access, playlistId);
    if (!songs) {
        co_return songs.failure();
    }
    // A playlist of this app holds a song once; the server would add it again.
    if (songs.value().contains(songId)) {
        co_return Result<void>::success();
    }
    co_return co_await appendSongs(access, playlistId, {songId});
}

QFuture<Result<void>> SubsonicService::removeFromPlaylist(ServiceAccess access, QString playlistId, QString songId)
{
    const Result<QStringList> songs = co_await playlistSongs(access, playlistId);
    if (!songs) {
        co_return songs.failure();
    }
    Query query;
    query.add(PlaylistId, playlistId);
    bool isThere = false;
    for (qsizetype place = 0; place < songs.value().size(); ++place) {
        if (songs.value().at(place) == songId) {
            query.add(QLatin1StringView("songIndexToRemove"), QString::number(place));
            isThere = true;
        }
    }
    if (!isThere) {
        co_return Result<void>::success();
    }
    co_return co_await tell(access, QStringLiteral("updatePlaylist"), query);
}

MusicService::Answer<ServiceStream> SubsonicService::stream(ServiceAccess access, QString songId)
{
    Query query;
    query.add(Id, songId);
    const Result<QJsonObject> answer = co_await ask(access, QStringLiteral("getSong"), query);
    if (!answer) {
        co_return answer.failure();
    }
    const QJsonObject song = answer.value().value(Song).toObject();
    const QString fileType = textOf(song, QLatin1StringView("suffix")).toLower();
    ServiceStream stream = streamOf(song, fileType);
    if (fileType.isEmpty() || playsFromTheWeb(fileType)) {
        query.add(QLatin1StringView("format"), QStringLiteral("raw"));
        if (isMp4(fileType)) {
            // It holds AAC or ALAC. Many servers say neither which nor how deep,
            // and some give AAC a depth too.
            const Mp4SoundKind kind = co_await soundKind(access, songId);
            stream.codec = kind.codec;
            stream.bitDepth = kind.bitDepth;
            stream.sampleRate = kind.sampleRate > 0 ? kind.sampleRate : stream.sampleRate;
        }
    } else {
        // MP3 is the one kind every server can convert to.
        query.add(QLatin1StringView("format"), QStringLiteral("mp3"))
            .add(QLatin1StringView("maxBitRate"), QStringLiteral("320"))
            .add(QLatin1StringView("estimateContentLength"), QStringLiteral("true"));
        stream = ServiceStream{.url = {}, .codec = QStringLiteral("mp3"), .bitrate = 320'000};
    }
    stream.url = addressOf(access, QStringLiteral("stream"), query);
    co_return stream;
}

QFuture<Mp4SoundKind> SubsonicService::soundKind(ServiceAccess access, QString songId)
{
    QByteArray bytes = co_await songBytes(access, songId, 0);
    const std::optional<qint64> place = mp4DescriptionPlace(bytes);
    if (!place) {
        co_return Mp4SoundKind{};
    }
    // Far into the file, or cut off by the end of what was read.
    std::optional<Mp4SoundKind> kind = mp4SoundKind(bytes.sliced(std::min<qint64>(*place, bytes.size())));
    if (!kind && *place > 0) {
        bytes = co_await songBytes(access, songId, *place);
        kind = mp4SoundKind(bytes);
    }
    co_return kind.value_or(Mp4SoundKind{});
}

// From the download, because some servers count every stream as a play.
QFuture<QByteArray> SubsonicService::songBytes(ServiceAccess access, QString songId, qint64 from)
{
    Query query;
    query.add(Id, songId);
    ServiceRequest request;
    request.url = addressOf(access, QStringLiteral("download"), query);
    request.headers.append({"Range", "bytes=" + QByteArray::number(from) + '-'
                                         + QByteArray::number(from + SongHeaderBytes - 1)});
    request.maxBytes = SongHeaderBytes;
    request.timeout = SongHeaderTimeout;
    const Result<net::HttpResponse> answer = co_await send(m_transport, std::move(request));
    constexpr int PartialContent = 206;
    co_return answer && answer.value().status == PartialContent ? answer.value().body : QByteArray();
}

MusicService::Answer<QByteArray> SubsonicService::cover(ServiceAccess access, QString coverId)
{
    Query query;
    query.add(Id, coverId).add(QLatin1StringView("size"), QStringLiteral("1200"));
    ServiceRequest request;
    request.url = addressOf(access, QStringLiteral("getCoverArt"), query);
    request.maxBytes = LargestCover;
    const Result<net::HttpResponse> answer = co_await send(m_transport, std::move(request));
    if (!answer) {
        co_return answer.failure();
    }
    // A missing picture is answered with a failure in words.
    if (answer.value().header("Content-Type").startsWith("application/json")) {
        co_return Failure::of(FailureKind::NotFound, QStringLiteral("no such picture"), 404);
    }
    co_return answer.value().body;
}

MusicService::Answer<ServiceLyrics> SubsonicService::lyrics(ServiceAccess access, QString songId)
{
    Query query;
    query.add(Id, songId);
    const Result<QJsonObject> answer = co_await ask(access, QStringLiteral("getLyricsBySongId"), query);
    if (!answer) {
        const FailureKind kind = answer.failure().kind;
        const bool isReachable = kind != FailureKind::Network && kind != FailureKind::Timeout
            && kind != FailureKind::Unauthorized && kind != FailureKind::Cancelled;
        if (isReachable) {
            // A server without this call, or without lyrics for the song.
            co_return ServiceLyrics();
        }
        co_return answer.failure();
    }
    const QList<QJsonObject> versions = objectsOf(answer.value()
                                                      .value(QLatin1StringView("lyricsList"))
                                                      .toObject()
                                                      .value(QLatin1StringView("structuredLyrics")));
    const auto timed = std::find_if(versions.cbegin(), versions.cend(), [](const QJsonObject& version) {
        return version.value(QLatin1StringView("synced")).toBool();
    });
    if (versions.isEmpty()) {
        co_return ServiceLyrics();
    }
    const bool isTimed = timed != versions.cend();
    const QJsonObject& best = isTimed ? *timed : versions.first();
    ServiceLyrics lyrics;
    QStringList plain;
    for (const QJsonObject& line : objectsOf(best.value(QLatin1StringView("line")))) {
        const QString text = textOf(line, QLatin1StringView("value"));
        plain.append(text);
        if (isTimed) {
            lyrics.synced.append({static_cast<qint64>(line.value(QLatin1StringView("start")).toDouble()), text});
        }
    }
    lyrics.plain = plain.join(QLatin1Char('\n'));
    co_return lyrics;
}

MusicService::Answer<QList<ServiceSong>> SubsonicService::related(ServiceAccess access, QString songId)
{
    Query query;
    query.add(Id, songId);
    const Result<QJsonObject> seed = co_await ask(access, QStringLiteral("getSong"), query);
    if (!seed) {
        co_return seed.failure();
    }
    query.add(QLatin1StringView("count"), QString::number(RelatedSongs));
    const Result<QJsonObject> similar = co_await ask(access, QStringLiteral("getSimilarSongs"), query);
    QList<QJsonObject> items;
    if (similar) {
        items = objectsOf(similar.value().value(QLatin1StringView("similarSongs")).toObject().value(Song));
    }

    // Many servers know nothing of what is similar; the genre fills up.
    const QString genre = textOf(seed.value().value(Song).toObject(), QLatin1StringView("genre"));
    if (items.size() < RelatedSongs) {
        Query random;
        random.add(QLatin1StringView("size"), QString::number(RelatedSongs));
        if (!genre.isEmpty()) {
            random.add(QLatin1StringView("genre"), genre);
        }
        const Result<QJsonObject> more = co_await ask(access, QStringLiteral("getRandomSongs"), random);
        if (!more && items.isEmpty()) {
            co_return more.failure();
        }
        if (more) {
            items += objectsOf(more.value().value(QLatin1StringView("randomSongs")).toObject().value(Song));
        }
    }

    QSet<QString> seen{songId};
    QList<ServiceSong> songs;
    for (const ServiceSong& song : songsOf(items)) {
        if (seen.contains(song.id) || songs.size() == RelatedSongs) {
            continue;
        }
        seen.insert(song.id);
        songs.append(song);
    }
    co_return songs;
}

} // namespace lmp::core::account::services
