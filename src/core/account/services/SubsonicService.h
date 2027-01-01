#pragma once

#include "core/account/services/Mp4SoundKind.h"
#include "core/account/services/MusicService.h"
#include "core/account/services/ServiceHttp.h"
#include "core/net/IHttpTransport.h"

namespace lmp::core::account::services {

// Navidrome and every other server with the Subsonic API, 1.13 or newer.
//
// Each request carries the sign-in in its query: the name with a salted hash
// of the password, or an API key where the server has them (OpenSubsonic). The
// hash is made once, at the sign-in, so the password is never kept.
//
// A server answers 200 to nearly everything and names a failure by number in
// the answer itself.
class SubsonicService final : public MusicService {
public:
    // The transport must outlive every request.
    explicit SubsonicService(net::IHttpTransport& transport)
        : m_transport(transport)
    {
    }

    [[nodiscard]] Answer<AccountServer> describe(AccountServerAddress address) override;
    // Without a name, `password` is an API key.
    [[nodiscard]] Answer<QJsonObject> signIn(QString address, QString name, QString password) override;
    [[nodiscard]] Answer<ServiceUser> user(ServiceAccess access) override;
    // There is nothing to end on the server.
    [[nodiscard]] QFuture<Result<void>> signOut(ServiceAccess access) override;

    [[nodiscard]] Answer<ServiceLibrary> library(ServiceAccess access) override;
    [[nodiscard]] Answer<QString> libraryMark(ServiceAccess access, QString last) override;
    [[nodiscard]] QFuture<Result<void>> setLiked(ServiceAccess access, QString songId, bool liked) override;
    [[nodiscard]] QFuture<Result<void>> recordPlay(ServiceAccess access, ServicePlay play) override;
    // The API has no way to do this: always NotAvailable.
    [[nodiscard]] QFuture<Result<void>> clearHistory(ServiceAccess access) override;

    [[nodiscard]] Answer<QString> createPlaylist(ServiceAccess access, QString name, QString description,
                                                 QStringList songIds) override;
    [[nodiscard]] QFuture<Result<void>> changePlaylist(ServiceAccess access, QString playlistId,
                                                       PlaylistChange change) override;
    [[nodiscard]] QFuture<Result<void>> deletePlaylist(ServiceAccess access, QString playlistId) override;
    [[nodiscard]] QFuture<Result<void>> addToPlaylist(ServiceAccess access, QString playlistId,
                                                      QString songId) override;
    [[nodiscard]] QFuture<Result<void>> removeFromPlaylist(ServiceAccess access, QString playlistId,
                                                           QString songId) override;

    [[nodiscard]] Answer<ServiceStream> stream(ServiceAccess access, QString songId) override;
    [[nodiscard]] Answer<QByteArray> cover(ServiceAccess access, QString coverId) override;
    [[nodiscard]] Answer<ServiceLyrics> lyrics(ServiceAccess access, QString songId) override;
    [[nodiscard]] Answer<QList<ServiceSong>> related(ServiceAccess access, QString songId) override;

private:
    // The inside of "subsonic-response", or the failure it names.
    [[nodiscard]] Answer<QJsonObject> ask(ServiceAccess access, QString view, Query query = {});
    [[nodiscard]] QFuture<bool> takesKeys(QString address);
    [[nodiscard]] QFuture<Result<void>> tell(ServiceAccess access, QString view, Query query);
    [[nodiscard]] Answer<QList<QJsonObject>> everySong(ServiceAccess access);
    [[nodiscard]] Answer<QList<QJsonObject>> songsAlbumByAlbum(ServiceAccess access);
    [[nodiscard]] Answer<QList<ServicePlaylist>> playlists(ServiceAccess access);
    [[nodiscard]] Answer<QStringList> playlistSongs(ServiceAccess access, QString playlistId);
    [[nodiscard]] Answer<QString> newestPlaylistNamed(ServiceAccess access, QString name);
    [[nodiscard]] QFuture<Result<void>> replaceSongs(ServiceAccess access, QString playlistId, QStringList songIds);
    [[nodiscard]] QFuture<Result<void>> appendSongs(ServiceAccess access, QString playlistId, QStringList songIds);

    // What an .m4a song holds, from its first bytes; empty when they don't tell.
    [[nodiscard]] QFuture<Mp4SoundKind> soundKind(ServiceAccess access, QString songId);
    [[nodiscard]] QFuture<QByteArray> songBytes(ServiceAccess access, QString songId, qint64 from);

    net::IHttpTransport& m_transport;
};

} // namespace lmp::core::account::services
