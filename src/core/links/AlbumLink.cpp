#include "core/links/AlbumLink.h"

#include <QRegularExpression>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

namespace lmp::core::links {

namespace {

[[nodiscard]] bool isCatalogId(const QString& id)
{
    static const QRegularExpression valid(QStringLiteral("\\A[A-Za-z0-9][A-Za-z0-9._-]{0,127}\\z"));
    return valid.match(id).hasMatch();
}

} // namespace

std::optional<AlbumLink> readAlbumLink(const QString& text)
{
    if (text.size() > LongestLink) {
        return std::nullopt;
    }
    const QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.scheme() != QLatin1StringView(LinkScheme)) {
        return std::nullopt;
    }

    AlbumLink link;
    link.play = url.host() == QLatin1StringView("play");
    if (!link.play && url.host() != QLatin1StringView("open")) {
        return std::nullopt;
    }

    const QStringList parts = url.path(QUrl::FullyDecoded).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (parts.size() != 2 || parts[0] != QLatin1StringView("album") || !isCatalogId(parts[1])) {
        return std::nullopt;
    }
    link.albumId = parts[1];
    if (!link.play) {
        return link;
    }

    link.trackId = QUrlQuery(url).queryItemValue(QStringLiteral("track"), QUrl::FullyDecoded);
    if (!link.trackId.isEmpty() && !isCatalogId(link.trackId)) {
        return std::nullopt;
    }
    return link;
}

} // namespace lmp::core::links
