#pragma once

#include <QFuture>
#include <QUrl>

#include <functional>

class QHostAddress;

namespace lmp::core::net {

// Whether an address may be opened. Asked before it is, and again for each
// address a server redirects to.
using AddressCheck = std::function<QFuture<bool>(const QUrl&)>;

// Reached over the internet: not this PC, a home network, or the inner network
// of a carrier or VPN.
[[nodiscard]] bool isPublicAddress(const QHostAddress& address);

// The two checks there are. The first is for addresses that strangers entered
// somewhere: one could name a machine in the listener's home. It looks the host
// up; Qt keeps that answer for a minute, so the connection made next goes where
// was checked.
//
// The calling thread needs a running event loop, and futures finish there.
[[nodiscard]] QFuture<bool> leadsToInternet(const QUrl& address);
[[nodiscard]] QFuture<bool> isWebAddress(const QUrl& address);

} // namespace lmp::core::net
