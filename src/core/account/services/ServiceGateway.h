#pragma once

#include "core/account/AccountServer.h"
#include "core/account/services/MusicService.h"
#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QFuture>
#include <QString>

#include <memory>
#include <optional>

namespace lmp::core::account::services {

// How the address of every song of this service begins; its player addresses
// are checked against it (isDirectFileUrl).
[[nodiscard]] QString songFilesStart(const AccountServer& server);

// A request of the account API ("/v1/…") meant for a service.
struct GatewayCall {
    net::HttpMethod method = net::HttpMethod::Get;
    QString pathAndQuery;
    QString bearerSession;
    QByteArray jsonBody;
    // For the library: the mark of the one the caller has, or an empty one. The
    // answer is 304 while nothing changed since, and carries a mark in LibraryMarkHeader.
    std::optional<QString> knownMark;
};

inline constexpr QByteArrayView LibraryMarkHeader = "ETag";

// Answers the account API's requests for a music service that has an API of
// its own: reads the request, asks the service in its words, and writes what
// it said as the account API's answer. The rest of the app keeps talking to
// one API.
//
// A request no service can serve fails with NotFound. Songs of another source
// are left out of lists, and a play of one is acknowledged and dropped, or the
// app would send it for ever.
class ServiceGateway final {
public:
    using Answer = QFuture<Result<net::HttpResponse>>;

    // The transport must outlive every request; the gateway need not.
    explicit ServiceGateway(net::IHttpTransport& transport);

    // `address.kind` names the service.
    [[nodiscard]] QFuture<Result<AccountServer>> describe(const AccountServerAddress& address);
    [[nodiscard]] Answer answer(const AccountServer& server, const GatewayCall& call);

private:
    [[nodiscard]] std::shared_ptr<MusicService> serviceOf(AccountServerKind kind) const;

    std::shared_ptr<MusicService> m_jellyfin;
    std::shared_ptr<MusicService> m_subsonic;
    std::shared_ptr<MusicService> m_emby;
};

} // namespace lmp::core::account::services
