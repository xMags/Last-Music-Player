#include "core/net/CheckedDownload.h"

#include "core/app/AppIdentity.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

#include <utility>

namespace lmp::core::net {

namespace {

constexpr int kHttpOk = 200;

[[nodiscard]] int statusOf(const QNetworkReply& reply)
{
    return reply.attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

} // namespace

CheckedDownload::CheckedDownload(QNetworkAccessManager& network, AddressCheck mayOpen, QObject* parent)
    : QObject(parent)
    , m_network(network)
    , m_mayOpen(std::move(mayOpen))
{
}

CheckedDownload::~CheckedDownload()
{
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
    }
}

void CheckedDownload::open(const QUrl& address, const Options& options)
{
    // Later, as an answer may be there at once.
    QMetaObject::invokeMethod(
        this, [this, address, options]() { check(address, options); }, Qt::QueuedConnection);
}

QByteArray CheckedDownload::take()
{
    return m_isOpen && m_reply ? m_reply->readAll() : QByteArray();
}

QUrl CheckedDownload::address() const
{
    return m_reply ? m_reply->url() : QUrl();
}

QByteArray CheckedDownload::contentType() const
{
    return header("Content-Type").toLower();
}

QByteArray CheckedDownload::header(QByteArrayView name) const
{
    return m_reply ? m_reply->rawHeader(name) : QByteArray();
}

void CheckedDownload::check(const QUrl& address, const Options& options)
{
    m_mayOpen(address).then(this, [this, address, options](bool mayOpen) {
        if (mayOpen) {
            start(address, options);
        } else {
            refuse();
        }
    });
}

void CheckedDownload::start(const QUrl& address, const Options& options)
{
    QNetworkRequest request(address);
    request.setHeaders(options.headers);
    request.setHeader(QNetworkRequest::UserAgentHeader, AppIdentity::publicUserAgent());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
    request.setTransferTimeout(options.timeout);
    m_reply = m_network.get(request);
    m_reply->setReadBufferSize(options.bufferBytes);
    connect(m_reply, &QNetworkReply::redirected, this, &CheckedDownload::checkRedirect);
    connect(m_reply, &QNetworkReply::metaDataChanged, this, &CheckedDownload::handleHeaders);
    connect(m_reply, &QNetworkReply::readyRead, this, [this]() {
        if (m_isOpen) {
            emit arrived();
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, &CheckedDownload::handleFinished);
}

void CheckedDownload::checkRedirect(const QUrl& address)
{
    m_mayOpen(address).then(this, [this](bool mayOpen) {
        if (!m_reply) {
            return;
        }
        if (mayOpen) {
            emit m_reply->redirectAllowed();
            return;
        }
        m_reply->disconnect(this);
        m_reply->abort();
        refuse();
    });
}

void CheckedDownload::handleHeaders()
{
    if (!m_isOpen && statusOf(*m_reply) == kHttpOk) {
        m_isOpen = true;
        emit opened();
    }
}

void CheckedDownload::handleFinished()
{
    const int status = statusOf(*m_reply);
    QString failure;
    if (status != 0 && status != kHttpOk) {
        failure = QStringLiteral("the server answered %1").arg(status);
    } else if (m_reply->error() != QNetworkReply::NoError) {
        failure = m_reply->errorString();
    }
    emit finished(failure);
}

void CheckedDownload::refuse()
{
    emit finished(QStringLiteral("the address is not allowed"));
}

} // namespace lmp::core::net
