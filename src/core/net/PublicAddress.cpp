#include "core/net/PublicAddress.h"

#include <QHostAddress>
#include <QHostInfo>
#include <QPromise>

#include <algorithm>
#include <memory>

namespace lmp::core::net {

namespace {

[[nodiscard]] bool hasWebHost(const QUrl& address)
{
    const QString scheme = address.scheme();
    return address.isValid() && !address.host().isEmpty()
        && (scheme == QLatin1StringView("https") || scheme == QLatin1StringView("http"));
}

} // namespace

bool isPublicAddress(const QHostAddress& address)
{
    static const QHostAddress carrierNetwork(QStringLiteral("100.64.0.0"));
    constexpr int CarrierNetworkBits = 10;

    // IPv6 has a way to write IPv4 addresses, too.
    bool isIpv4 = false;
    const quint32 ipv4 = address.toIPv4Address(&isIpv4);
    const QHostAddress plain = isIpv4 ? QHostAddress(ipv4) : address;
    return plain.isGlobal() && !plain.isPrivateUse() && !plain.isSiteLocal()
        && !plain.isInSubnet(carrierNetwork, CarrierNetworkBits);
}

QFuture<bool> leadsToInternet(const QUrl& address)
{
    if (!hasWebHost(address)) {
        return QtFuture::makeReadyValueFuture(false);
    }
    if (QHostAddress written; written.setAddress(address.host())) {
        return QtFuture::makeReadyValueFuture(isPublicAddress(written));
    }

    const auto promise = std::make_shared<QPromise<bool>>();
    promise->start();
    QHostInfo::lookupHost(address.host(), [promise](const QHostInfo& host) {
        const QList<QHostAddress> addresses = host.addresses();
        promise->addResult(!addresses.isEmpty() && std::ranges::all_of(addresses, &isPublicAddress));
        promise->finish();
    });
    return promise->future();
}

QFuture<bool> isWebAddress(const QUrl& address)
{
    return QtFuture::makeReadyValueFuture(hasWebHost(address));
}

} // namespace lmp::core::net
