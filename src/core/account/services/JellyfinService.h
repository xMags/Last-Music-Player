#pragma once

#include "core/account/services/MusicService.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

namespace lmp::core::account::services {

// A Jellyfin server, 10.8 or newer, through its own web API.
//
// Every call names this app and carries the access token in the Authorization
// header; only the address of a song, which the audio player opens, has the
// token in its query. A play is told as a start and a stop, which is what
// makes the server count it; the server always takes its own time for it.
//
// Emby speaks the older form of the same API: EmbyService is this one with the
// calls that differ.
class JellyfinService : public MusicService {
public:
    // The transport must outlive every request.
    explicit JellyfinService(net::IHttpTransport& transport)
        : m_transport(transport)
    {
    }

    [[nodiscard]] Answer<AccountServer> describe(AccountServerAddress address) override;
    [[nodiscard]] Answer<QJsonObject> signIn(QString address, QString name, QString password) override;
    [[nodiscard]] Answer<ServiceUser> user(ServiceAccess access) override;
    [[nodiscard]] QFuture<Result<void>> signOut(ServiceAccess access) override;

    [[nodiscard]] Answer<ServiceLibrary> library(ServiceAccess access) override;
    [[nodiscard]] Answer<QString> libraryMark(ServiceAccess access, QString last) override;
    [[nodiscard]] QFuture<Result<void>> setLiked(ServiceAccess access, QString songId, bool liked) override;
    [[nodiscard]] QFuture<Result<void>> recordPlay(ServiceAccess access, ServicePlay play) override;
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

protected:
    [[nodiscard]] QFuture<Result<net::HttpResponse>> call(ServiceAccess access, net::HttpMethod method, QString path,
                                                          QJsonObject body = {});
    [[nodiscard]] Answer<QJsonObject> read(ServiceAccess access, QString pathAndQuery);
    // For a call whose answer says nothing more.
    [[nodiscard]] QFuture<Result<void>> tell(ServiceAccess access, net::HttpMethod method, QString path,
                                             QJsonObject body = {});
    // What the server at this address says about itself to anyone.
    [[nodiscard]] Answer<QJsonObject> publicInfo(AccountServerAddress address);
    [[nodiscard]] static AccountServer serverAt(const AccountServerAddress& address, AccountServerKind kind,
                                                const QJsonObject& publicInfo, const QString& product);
    // People copy the address from the page they are on.
    [[nodiscard]] static AccountServerAddress withoutWebPage(AccountServerAddress address);

private:
    // The server's own clock, as it writes times.
    [[nodiscard]] virtual Answer<QString> serverTime(ServiceAccess access);
    // What a song has to be asked for by name.
    [[nodiscard]] virtual QString songFields() const;
    // The query parameter that carries the sign-in in a song's address.
    [[nodiscard]] virtual QString tokenParameter() const;

    [[nodiscard]] Answer<QList<QJsonObject>> everySong(ServiceAccess access, QString filter, QString fields);
    [[nodiscard]] Answer<QList<ServicePlaylist>> playlists(ServiceAccess access);

    net::IHttpTransport& m_transport;
};

} // namespace lmp::core::account::services
