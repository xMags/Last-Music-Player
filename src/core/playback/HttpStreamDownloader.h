#pragma once

#include "core/playback/IStreamDownloader.h"

#include <QNetworkAccessManager>
#include <QObject>

namespace lmp::core {

// The extension for a stream's Content-Type: mpeg/mp3 ".mp3", mp4/m4a/aac
// ".m4a", webm ".webm", ogg/opus ".ogg", wav ".wav", flac ".flac", anything
// else ".bin".
[[nodiscard]] QString streamExtensionForContentType(const QString& contentType);

// Fetches a stream over HTTP(S) into a file, writing each piece as it
// arrives, so a whole song is never held in memory. Redirects are followed
// only to the same origin (an addon's address can carry its key). A
// transfer that stalls for 30 s fails. The address is never logged.
//
// GUI thread only.
class HttpStreamDownloader final : public QObject, public IStreamDownloader {
    Q_OBJECT

public:
    static constexpr int StallTimeoutMs = 30000;

    explicit HttpStreamDownloader(QObject* parent = nullptr);

    [[nodiscard]] QFuture<Result<QString>> download(const QUrl& streamUrl, const QString& partPath) override;

private:
    QNetworkAccessManager m_network;
};

} // namespace lmp::core
