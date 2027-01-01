#pragma once

#include "core/async/Result.h"
#include "core/net/HttpMessage.h"
#include "core/net/IHttpTransport.h"

#include <QByteArray>
#include <QFuture>
#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>
#include <QUrl>

#include <chrono>
#include <utility>

// Requests to a music service, and reading what it answers. Services differ in
// how strictly they write JSON (a number for an id, one object where others
// send a list), so a value of another type is read where its meaning is clear
// and counts as missing otherwise.
namespace lmp::core::account::services {

// "name=value&…", every value percent-encoded.
class Query {
public:
    Query& add(QLatin1StringView name, const QString& value);
    [[nodiscard]] const QString& text() const { return m_text; }

private:
    QString m_text;
};

struct ServiceRequest {
    net::HttpMethod method = net::HttpMethod::Get;
    QString url;
    net::HttpHeaders headers;
    QByteArray body;
    qint64 maxBytes = 64LL * 1024 * 1024;
    // A page of a large library can take a small home server a while.
    std::chrono::milliseconds timeout = std::chrono::seconds(60);
};

[[nodiscard]] QFuture<Result<net::HttpResponse>> send(net::IHttpTransport& transport, ServiceRequest request);
// The answer as a JSON object; InvalidResponse for anything else.
[[nodiscard]] QFuture<Result<QJsonObject>> askObject(net::IHttpTransport& transport, ServiceRequest request);

// An empty object when the text is none.
[[nodiscard]] QJsonObject objectFrom(const QByteArray& json);
[[nodiscard]] QByteArray toJson(const QJsonObject& object);

// Text, or a whole number written out.
[[nodiscard]] QString textOf(const QJsonObject& object, QLatin1StringView key);
// The objects of a list; a lone object counts as a list of one.
[[nodiscard]] QList<QJsonObject> objectsOf(const QJsonValue& value);
// An ISO 8601 time as this app writes them (UTC, milliseconds); empty when it is none.
[[nodiscard]] QString timeOf(const QJsonObject& object, QLatin1StringView key);

[[nodiscard]] QFuture<Result<void>> succeeded();

} // namespace lmp::core::account::services
