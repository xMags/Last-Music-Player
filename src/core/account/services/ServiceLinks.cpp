#include "core/account/services/ServiceLinks.h"

#include <QByteArray>
#include <QLatin1StringView>
#include <QUrl>

namespace lmp::core::account::services {

namespace {

constexpr QLatin1StringView CoverLinkStart{"/v1/music/art/x-"};
// As many as a cover link may hold, in base64.
constexpr qsizetype MaxCoverIdBytes = 300;
constexpr auto LinkEncoding = QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals;

[[nodiscard]] QString songLinkStart(const AccountServer& server)
{
    return QStringLiteral("https://") + accountServerKey(server.address()) + QStringLiteral(".service.invalid/songs/");
}

} // namespace

QString songLink(const AccountServer& server, const QString& songId)
{
    return songLinkStart(server) + QString::fromLatin1(QUrl::toPercentEncoding(songId));
}

QString songIdFrom(const AccountServer& server, const QString& link)
{
    const QString start = songLinkStart(server);
    return link.startsWith(start) ? QUrl::fromPercentEncoding(link.sliced(start.size()).toUtf8()) : QString();
}

QString coverLink(const QString& coverId)
{
    const QByteArray id = coverId.toUtf8();
    if (id.isEmpty() || id.size() > MaxCoverIdBytes) {
        return {};
    }
    return CoverLinkStart + QString::fromLatin1(id.toBase64(LinkEncoding));
}

QString coverIdFrom(const QString& link)
{
    return link.startsWith(CoverLinkStart)
        ? QString::fromUtf8(QByteArray::fromBase64(link.sliced(CoverLinkStart.size()).toLatin1(), LinkEncoding))
        : QString();
}

} // namespace lmp::core::account::services
