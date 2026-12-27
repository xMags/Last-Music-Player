#include "core/playback/HttpStreamDownloader.h"

#include <QFile>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPromise>

#include <memory>

namespace lmp::core {

QString streamExtensionForContentType(const QString& contentType)
{
    const QString type = contentType.toLower();
    if (type.contains(QLatin1StringView("mpeg")) || type.contains(QLatin1StringView("mp3"))) {
        return QStringLiteral(".mp3");
    }
    if (type.contains(QLatin1StringView("mp4")) || type.contains(QLatin1StringView("m4a"))
        || type.contains(QLatin1StringView("aac"))) {
        return QStringLiteral(".m4a");
    }
    if (type.contains(QLatin1StringView("webm"))) {
        return QStringLiteral(".webm");
    }
    if (type.contains(QLatin1StringView("ogg")) || type.contains(QLatin1StringView("opus"))) {
        return QStringLiteral(".ogg");
    }
    if (type.contains(QLatin1StringView("wav"))) {
        return QStringLiteral(".wav");
    }
    if (type.contains(QLatin1StringView("flac"))) {
        return QStringLiteral(".flac");
    }
    return QStringLiteral(".bin");
}

HttpStreamDownloader::HttpStreamDownloader(QObject* parent)
    : QObject(parent)
{
}

QFuture<Result<QString>> HttpStreamDownloader::download(const QUrl& streamUrl, const QString& partPath)
{
    auto promise = std::make_shared<QPromise<Result<QString>>>();
    promise->start();
    QFuture<Result<QString>> future = promise->future();
    const auto finishWith = [promise](Result<QString> result) {
        promise->addResult(std::move(result));
        promise->finish();
    };

    auto file = std::make_shared<QFile>(partPath);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        finishWith(Failure::of(FailureKind::Unknown, QStringLiteral("The cache file could not be written.")));
        return future;
    }
    QNetworkRequest request(streamUrl);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy);
    request.setTransferTimeout(StallTimeoutMs);
    QNetworkReply* reply = m_network.get(request);

    auto failed = std::make_shared<bool>(false);
    connect(reply, &QNetworkReply::readyRead, reply, [reply, file, failed]() {
        const QByteArray piece = reply->readAll();
        if (!*failed && file->write(piece) != piece.size()) {
            *failed = true;
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, reply, [reply, file, failed, finishWith]() {
        reply->deleteLater();
        const QByteArray rest = reply->readAll();
        if (!*failed && !rest.isEmpty() && file->write(rest) != rest.size()) {
            *failed = true;
        }
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = !*failed && reply->error() == QNetworkReply::NoError && status >= 200 && status < 300
            && file->flush();
        file->close();
        if (!ok) {
            finishWith(Failure::of(FailureKind::Network, QStringLiteral("The song could not be fetched ahead.")));
            return;
        }
        finishWith(streamExtensionForContentType(reply->header(QNetworkRequest::ContentTypeHeader).toString()));
    });
    return future;
}

} // namespace lmp::core
