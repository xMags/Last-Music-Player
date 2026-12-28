#include "core/melometa/ListsAddress.h"

#include "core/net/RemoteUrlPolicy.h"

#include <QLatin1StringView>
#include <QtGlobal>

namespace lmp::core::melometa {

namespace {

// Made and published every day by https://github.com/xMags/Last-Music-Addons.
constexpr QLatin1StringView kListsAddress{"https://melometa-lists.melometa.workers.dev/"};

} // namespace

QUrl listsFolderUrl(const QString& text, ListsHost host)
{
    QUrl url(text, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty() || url.hasQuery() || url.hasFragment()) {
        return {};
    }
    const bool localHttp = host == ListsHost::Developer && url.scheme() == QLatin1StringView("http")
        && net::isLoopbackHost(url.host());
    if (url.scheme() != QLatin1StringView("https") && !localHttp) {
        return {};
    }

    if (!url.path().endsWith(QLatin1Char('/'))) {
        url.setPath(url.path() + QLatin1Char('/'));
    }
    return url;
}

QUrl listsAddress()
{
#ifndef QT_NO_DEBUG
    const QString developerAddress = qEnvironmentVariable(ListsAddressVariable);
    if (!developerAddress.isEmpty()) {
        return listsFolderUrl(developerAddress, ListsHost::Developer);
    }
#endif
    return listsFolderUrl(kListsAddress, ListsHost::Published);
}

} // namespace lmp::core::melometa
