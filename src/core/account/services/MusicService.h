#pragma once

#include "core/account/AccountServer.h"
#include "core/async/Result.h"

#include <QByteArray>
#include <QFuture>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QtGlobal>

#include <optional>

// A music service with an API of its own (Jellyfin, Emby, Subsonic) as an account of
// this app. Each says the same few things in its own words; ServiceGateway
// turns them into the answers the account API gives, so the rest of the app
// does not know the difference.
namespace lmp::core::account::services {

// The detail of a failure: the server's owner has to pay before apps may connect.
// Not an HTTP status, which would make the waiting likes and plays count as refused.
inline constexpr QLatin1StringView TrialEnded{"subsonic trial ended"};
// The detail of a refused password on a server that takes API keys, and may
// take nothing else.
inline constexpr QLatin1StringView KeyOffered{"the server takes API keys"};

struct ServiceSong {
    QString id;
    QString title;
    QString artist;
    QString album;
    QString albumId;
    QString artistId;
    QString genre;
    // What cover() takes; empty without a picture.
    QString coverId;
    double durationSeconds = 0;
    // ISO 8601 times; empty when unknown.
    QString addedAt;
    QString lastPlayedAt;
    int playCount = 0;
    bool liked = false;
};

struct ServicePlaylist {
    QString id;
    QString name;
    QString description;
    QString updatedAt;
    QStringList songIds;
};

struct ServiceLibrary {
    QList<ServiceSong> songs;
    QList<ServicePlaylist> playlists;
};

struct ServiceUser {
    QString id;
    QString name;
};

struct ServiceStream {
    // Carries the sign-in: for the player alone, never saved, shown or shared.
    QString url;
    // What the song is stored as; empty and 0 when unknown.
    QString codec;
    int bitDepth = 0;
    int sampleRate = 0;
    int bitrate = 0;
};

struct ServicePlay {
    QString songId;
    QString playedAt;
    double positionSeconds = 0;
};

struct PlaylistChange {
    std::optional<QString> name;
    std::optional<QString> description;
    // Every song of the playlist from now on, each once.
    std::optional<QStringList> songIds;
};

struct ServiceLyricLine {
    qint64 timeMs = 0;
    QString text;
};

struct ServiceLyrics {
    QString plain;
    QList<ServiceLyricLine> synced;
};

// Where the service is, and who asks.
struct ServiceAccess {
    // "https://host/path", without a trailing slash.
    QString address;
    // What signIn() gave, as the service itself packed it.
    QJsonObject session;
};

// Lives as long as any request of its own (ServiceGateway holds it until the
// answer). A failure with the kind Unauthorized signs the account out.
class MusicService {
public:
    virtual ~MusicService() = default;

    template <typename T>
    using Answer = QFuture<Result<T>>;

    // Whether the service is at this address, and what it offers.
    [[nodiscard]] virtual Answer<AccountServer> describe(AccountServerAddress address) = 0;
    // The session to keep. Never holds the password itself.
    [[nodiscard]] virtual Answer<QJsonObject> signIn(QString address, QString name, QString password) = 0;
    [[nodiscard]] virtual Answer<ServiceUser> user(ServiceAccess access) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> signOut(ServiceAccess access) = 0;

    [[nodiscard]] virtual Answer<ServiceLibrary> library(ServiceAccess access) = 0;
    // A few small questions instead of the whole library: answers with `last`,
    // an earlier answer of this call, while no song, like, play or playlist
    // changed since, and with a new mark otherwise. Empty: cannot be told.
    [[nodiscard]] virtual Answer<QString> libraryMark(ServiceAccess access, QString last) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> setLiked(ServiceAccess access, QString songId, bool liked) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> recordPlay(ServiceAccess access, ServicePlay play) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> clearHistory(ServiceAccess access) = 0;

    // Answers with the new playlist's id.
    [[nodiscard]] virtual Answer<QString> createPlaylist(ServiceAccess access, QString name, QString description,
                                                         QStringList songIds) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> changePlaylist(ServiceAccess access, QString playlistId,
                                                               PlaylistChange change) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> deletePlaylist(ServiceAccess access, QString playlistId) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> addToPlaylist(ServiceAccess access, QString playlistId,
                                                              QString songId) = 0;
    [[nodiscard]] virtual QFuture<Result<void>> removeFromPlaylist(ServiceAccess access, QString playlistId,
                                                                   QString songId) = 0;

    [[nodiscard]] virtual Answer<ServiceStream> stream(ServiceAccess access, QString songId) = 0;
    [[nodiscard]] virtual Answer<QByteArray> cover(ServiceAccess access, QString coverId) = 0;
    [[nodiscard]] virtual Answer<ServiceLyrics> lyrics(ServiceAccess access, QString songId) = 0;
    // Songs to play after this one, without it.
    [[nodiscard]] virtual Answer<QList<ServiceSong>> related(ServiceAccess access, QString songId) = 0;
};

// Whether the audio player opens a file of this kind from a web address. The
// service is asked to convert any other.
[[nodiscard]] bool playsFromTheWeb(const QString& fileType);

} // namespace lmp::core::account::services
