#include "core/account/services/ServiceHttp.h"

#include "core/async/Coroutine.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QTimeZone>

#include <chrono>
#include <cmath>

namespace lmp::core::account::services {

namespace {

// A page of a large library can take a small home server a while.
constexpr std::chrono::seconds RequestTimeout{60};
// A larger answer is read on the thread pool, or the window would stop for it.
constexpr qsizetype LargestReadAtOnce = 64 * 1024;
constexpr double LargestWholeNumber = 9'007'199'254'740'992.0;

[[nodiscard]] Result<QJsonObject> readObject(const QByteArray& body)
{
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(body, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return Failure::of(FailureKind::InvalidResponse, QStringLiteral("the service's answer is no JSON object"));
    }
    return document.object();
}

} // namespace

Query& Query::add(QLatin1StringView name, const QString& value)
{
    if (!m_text.isEmpty()) {
        m_text += QLatin1Char('&');
    }
    m_text += name + QLatin1Char('=') + QString::fromLatin1(QUrl::toPercentEncoding(value));
    return *this;
}

QFuture<Result<net::HttpResponse>> send(net::IHttpTransport& transport, ServiceRequest request)
{
    net::HttpRequest sent;
    sent.method = request.method;
    sent.url = QUrl(request.url, QUrl::StrictMode);
    sent.headers = std::move(request.headers);
    sent.body = std::move(request.body);
    sent.timeout = RequestTimeout;
    sent.maxResponseBytes = request.maxBytes;
    return transport.send(sent);
}

QFuture<Result<QJsonObject>> askObject(net::IHttpTransport& transport, ServiceRequest request)
{
    const Result<net::HttpResponse> answer = co_await send(transport, std::move(request));
    if (!answer) {
        co_return answer.failure();
    }
    const QByteArray body = answer.value().body;
    if (body.size() <= LargestReadAtOnce) {
        co_return readObject(body);
    }
    co_return co_await async::inBackground([body]() { return readObject(body); });
}

QJsonObject objectFrom(const QByteArray& json)
{
    return QJsonDocument::fromJson(json).object();
}

QByteArray toJson(const QJsonObject& object)
{
    return QJsonDocument(object).toJson(QJsonDocument::Compact);
}

QString textOf(const QJsonObject& object, QLatin1StringView key)
{
    const QJsonValue value = object.value(key);
    if (value.isString()) {
        return value.toString();
    }
    const double number = value.toDouble(NAN);
    const bool isWhole = std::isfinite(number) && std::abs(number) < LargestWholeNumber && std::floor(number) == number;
    return isWhole ? QString::number(static_cast<qint64>(number)) : QString();
}

QList<QJsonObject> objectsOf(const QJsonValue& value)
{
    if (value.isObject()) {
        return {value.toObject()};
    }
    QList<QJsonObject> objects;
    for (const QJsonValue entry : value.toArray()) {
        if (entry.isObject()) {
            objects.append(entry.toObject());
        }
    }
    return objects;
}

QString timeOf(const QJsonObject& object, QLatin1StringView key)
{
    QDateTime time = QDateTime::fromString(object.value(key).toString(), Qt::ISODateWithMs);
    if (!time.isValid()) {
        return {};
    }
    // Without a zone a service means UTC.
    if (time.timeSpec() == Qt::LocalTime) {
        time.setTimeZone(QTimeZone::UTC);
    }
    return time.toUTC().toString(Qt::ISODateWithMs);
}

QFuture<Result<void>> succeeded()
{
    return QtFuture::makeReadyValueFuture(Result<void>::success());
}

} // namespace lmp::core::account::services
