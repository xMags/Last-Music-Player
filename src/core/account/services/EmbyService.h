#pragma once

#include "core/account/services/JellyfinService.h"

namespace lmp::core::account::services {

// An Emby server, 4.8 or newer. Jellyfin began as a copy of Emby, so most calls
// are the same; here are the ones that are not.
class EmbyService final : public JellyfinService {
public:
    using JellyfinService::JellyfinService;

    [[nodiscard]] Answer<AccountServer> describe(AccountServerAddress address) override;
    [[nodiscard]] Answer<ServiceUser> user(ServiceAccess access) override;

    [[nodiscard]] QFuture<Result<void>> recordPlay(ServiceAccess access, ServicePlay play) override;

    [[nodiscard]] Answer<QString> createPlaylist(ServiceAccess access, QString name, QString description,
                                                 QStringList songIds) override;
    [[nodiscard]] QFuture<Result<void>> changePlaylist(ServiceAccess access, QString playlistId,
                                                       PlaylistChange change) override;

    [[nodiscard]] Answer<ServiceLyrics> lyrics(ServiceAccess access, QString songId) override;

private:
    [[nodiscard]] Answer<QString> serverTime(ServiceAccess access) override;
    [[nodiscard]] QString songFields() const override;
    [[nodiscard]] QString tokenParameter() const override;

    [[nodiscard]] QFuture<Result<void>> describePlaylist(ServiceAccess access, QString playlistId, PlaylistChange change);
    [[nodiscard]] QFuture<Result<void>> replaceSongs(ServiceAccess access, QString playlistId, QStringList songIds);
    [[nodiscard]] QFuture<Result<void>> appendSongs(ServiceAccess access, QString playlistId, QStringList songIds);
};

} // namespace lmp::core::account::services
