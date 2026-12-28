#include "core/radiometa/DirectoryServers.h"

#include "core/net/Json.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QUrl>

#include <algorithm>
#include <chrono>
#include <utility>

namespace lmp::core::radiometa {

namespace {

constexpr QLatin1StringView kServerNameEnd{".api.radio-browser.info"};
constexpr std::chrono::seconds ListTimeout{6};
constexpr qint64 MostListBytes = 64 * 1024;
// More would only make a long wait longer.
constexpr qsizetype MostServersAsked = 3;

[[nodiscard]] net::HttpRequest listRequest()
{
    net::HttpRequest request;
    request.url = QUrl(QLatin1StringView("https://") + DirectoryServers::DirectoryHost
                       + QLatin1StringView("/json/servers"));
    request.timeout = ListTimeout;
    request.maxResponseBytes = MostListBytes;
    return request;
}

// Another server may still have the answer.
[[nodiscard]] bool isServersFault(const Failure& failure)
{
    switch (failure.kind) {
    case FailureKind::Network:
    case FailureKind::Timeout:
    case FailureKind::Server:
    case FailureKind::RateLimited:
    case FailureKind::InvalidResponse:
        return true;
    default:
        return false;
    }
}

} // namespace

DirectoryServers::DirectoryServers(net::IHttpTransport& transport, QByteArray userAgent, QObject* parent)
    : QObject(parent)
    , m_transport(transport)
    , m_userAgent(std::move(userAgent))
{
}

QFuture<Result<net::HttpResponse>> DirectoryServers::send(const net::HttpRequest& request)
{
    net::HttpRequest signedRequest = request;
    signedRequest.headers.append({QByteArrayLiteral("User-Agent"), m_userAgent});
    if (!m_servers.isEmpty()) {
        return askOneOf(m_servers.first(std::min(m_servers.size(), MostServersAsked)), signedRequest);
    }

    net::HttpRequest list = listRequest();
    list.headers.append({QByteArrayLiteral("User-Agent"), m_userAgent});
    return m_transport.send(list)
        .then(this,
              [this, signedRequest](const Result<net::HttpResponse>& answer) {
                  takeList(answer);
                  const QStringList servers = m_servers.isEmpty() ? QStringList{QString(DirectoryHost)} : m_servers;
                  return askOneOf(servers.first(std::min(servers.size(), MostServersAsked)), signedRequest);
              })
        .unwrap();
}

QFuture<Result<net::HttpResponse>> DirectoryServers::askOneOf(QStringList servers, const net::HttpRequest& request)
{
    const QString server = servers.takeFirst();
    net::HttpRequest addressed = request;
    addressed.url.setHost(server);
    return m_transport.send(addressed)
        .then(this,
              [this, server, servers, request](const Result<net::HttpResponse>& answer) {
                  if (answer || !isServersFault(answer.failure())) {
                      return QtFuture::makeReadyValueFuture(answer);
                  }
                  // The next questions start with one that may work.
                  if (m_servers.removeOne(server)) {
                      m_servers.append(server);
                  }
                  return servers.isEmpty() ? QtFuture::makeReadyValueFuture(answer) : askOneOf(servers, request);
              })
        .unwrap();
}

void DirectoryServers::takeList(const Result<net::HttpResponse>& answer)
{
    const Result<QJsonArray> list = answer ? json::parseArray(answer.value().body) : Result<QJsonArray>(QJsonArray());
    if (!list || !m_servers.isEmpty()) {
        return;
    }
    // A server is listed once for each of its addresses.
    for (const QJsonValue& server : list.value()) {
        const QString name = server.toObject().value(QLatin1StringView("name")).toString();
        if (name.endsWith(kServerNameEnd) && !m_servers.contains(name)) {
            m_servers.append(name);
        }
    }
    std::ranges::shuffle(m_servers, *QRandomGenerator::global());
}

} // namespace lmp::core::radiometa
