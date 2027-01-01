#pragma once

#include "core/account/AccountServer.h"

#include <QString>

// How a service's songs and pictures are named in this app. The names say
// nothing about where the service is and hold no sign-in, so they may be
// saved, and only the account they came from can use them.
namespace lmp::core::account::services {

// "https://<server key>.service.invalid/songs/<id>". Names under .invalid
// never exist, so nothing can answer one by mistake.
[[nodiscard]] QString songLink(const AccountServer& server, const QString& songId);
// The id in a link of this server; empty for any other link.
[[nodiscard]] QString songIdFrom(const AccountServer& server, const QString& link);

// An account cover link (net::accountCoverLinkPath) that holds the service's
// own id for the picture; empty for an empty or overlong id.
[[nodiscard]] QString coverLink(const QString& coverId);
[[nodiscard]] QString coverIdFrom(const QString& link);

} // namespace lmp::core::account::services
