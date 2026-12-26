#include "core/addon/AddonClient.h"

#include <QLatin1StringView>

namespace lmp::core::addon {

namespace {

constexpr qint64 kMaxAnswerBytes = 256 * 1024;
// Up to 300 songs, each with a long cover address.
constexpr qint64 kMaxHomeAnswerBytes = 2 * 1024 * 1024;
constexpr int kStatusBadRequest = 400;

[[nodiscard]] QByteArray bearer(const AddonConnection& connection)
{
    return QByteArrayLiteral("Bearer ") + connection.key.toUtf8();
}

[[nodiscard]] QString streamPath(const QString& songId)
{
    return QStringLiteral("/v1/stream/") + QString::fromLatin1(QUrl::toPercentEncoding(songId));
}

[[nodiscard]] Failure unreadable(const QString& what)
{
    return Failure::of(FailureKind::InvalidResponse, QStringLiteral("unreadable addon ") + what);
}

[[nodiscard]] Result<void> withoutBody(const Result<net::HttpResponse>& response)
{
    return response ? Result<void>::success() : Result<void>(response.failure());
}

} // namespace

AddonClient::AddonClient(net::IHttpTransport& transport)
    : m_transport(transport)
{
}

QFuture<Result<AddonManifest>> AddonClient::manifest(const QString& baseUrl)
{
    net::HttpRequest request;
    request.url = QUrl(baseUrl + QStringLiteral("/manifest"), QUrl::StrictMode);
    request.headers = {{"Accept", "application/json"}};
    request.timeout = ManifestTimeout;
    request.maxResponseBytes = kMaxAnswerBytes;
    return m_transport.send(request).then(
        [baseUrl](const Result<net::HttpResponse>& response) -> Result<AddonManifest> {
            if (!response) {
                return response.failure();
            }
            const std::optional<AddonManifest> manifest = parseManifest(response.value().body, baseUrl);
            return manifest ? Result<AddonManifest>(*manifest) : unreadable(QStringLiteral("manifest"));
        });
}

QFuture<Result<void>> AddonClient::checkKey(const AddonConnection& connection)
{
    // The contract has no call just for this. A search for nothing is
    // refused as a bad request, but only once the key was accepted.
    return post(connection, QStringLiteral("/v1/match"), QByteArrayLiteral("{}"))
        .then([](const Result<net::HttpResponse>& response) -> Result<void> {
            if (!response && response.failure().httpStatus == kStatusBadRequest) {
                return Result<void>::success();
            }
            if (!response && response.failure().kind == FailureKind::Forbidden) {
                Failure refused = response.failure();
                refused.kind = FailureKind::Unauthorized;
                return refused;
            }
            return withoutBody(response);
        });
}

QFuture<Result<QList<AddonSong>>> AddonClient::findSongs(const AddonConnection& connection, const Track& track)
{
    return post(connection, QStringLiteral("/v1/match"), matchRequest(track))
        .then([](const Result<net::HttpResponse>& response) -> Result<QList<AddonSong>> {
            if (!response) {
                return response.failure();
            }
            const std::optional<QList<AddonSong>> songs = parseSongs(response.value().body);
            return songs ? Result<QList<AddonSong>>(*songs) : unreadable(QStringLiteral("songs"));
        });
}

QFuture<Result<QList<AddonRow>>> AddonClient::homeRows(const AddonConnection& connection)
{
    net::HttpRequest request;
    request.url = QUrl(connection.baseUrl + QStringLiteral("/v1/home"), QUrl::StrictMode);
    request.headers = {{"Authorization", bearer(connection)}, {"Accept", "application/json"}};
    request.timeout = HomeTimeout;
    request.maxResponseBytes = kMaxHomeAnswerBytes;
    const AddonHost host{connection.addonId, connection.baseUrl};
    return m_transport.send(request).then(
        [host](const Result<net::HttpResponse>& response) -> Result<QList<AddonRow>> {
            if (!response) {
                return response.failure();
            }
            const std::optional<QList<AddonRow>> rows = parseHomeRows(response.value().body, host);
            return rows ? Result<QList<AddonRow>>(*rows) : unreadable(QStringLiteral("rows"));
        });
}

QFuture<Result<void>> AddonClient::prepare(const AddonConnection& connection, const QString& songId)
{
    const QString path = QStringLiteral("/v1/prepare/") + QString::fromLatin1(QUrl::toPercentEncoding(songId));
    return post(connection, path, {}).then(withoutBody);
}

QFuture<Result<void>> AddonClient::checkStream(const AddonConnection& connection, const QString& songId)
{
    net::HttpRequest request;
    request.url = QUrl(connection.baseUrl + streamPath(songId), QUrl::StrictMode);
    request.headers = {{"Authorization", bearer(connection)}};
    request.timeout = StreamTimeout;
    request.maxResponseBytes = kMaxAnswerBytes;
    request.headersOnly = true;
    return m_transport.send(request).then(withoutBody);
}

QUrl AddonClient::streamUrl(const AddonConnection& connection, const QString& songId)
{
    const QString key = QString::fromLatin1(QUrl::toPercentEncoding(connection.key));
    return QUrl(connection.baseUrl + streamPath(songId) + QStringLiteral("?access_token=") + key, QUrl::StrictMode);
}

QFuture<Result<net::HttpResponse>> AddonClient::post(const AddonConnection& connection, const QString& path,
                                                     const QByteArray& jsonBody)
{
    net::HttpRequest request;
    request.method = net::HttpMethod::Post;
    request.url = QUrl(connection.baseUrl + path, QUrl::StrictMode);
    request.headers = {{"Authorization", bearer(connection)},
                       {"Accept", "application/json"},
                       {"Content-Type", "application/json"}};
    request.body = jsonBody;
    request.timeout = SearchTimeout;
    request.maxResponseBytes = kMaxAnswerBytes;
    return m_transport.send(request);
}

} // namespace lmp::core::addon
