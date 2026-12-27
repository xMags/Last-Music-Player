#pragma once

#include "core/async/Result.h"

#include <QFuture>
#include <QString>
#include <QUrl>

namespace lmp::core {

// Fetches a stream into a file. Answers with the file name extension that
// suits the content type (".mp3", ".m4a", ...); a failure when the transfer
// did not complete. The file at `partPath` may be left behind on failure.
class IStreamDownloader {
public:
    virtual ~IStreamDownloader() = default;
    [[nodiscard]] virtual QFuture<Result<QString>> download(const QUrl& streamUrl, const QString& partPath) = 0;

protected:
    IStreamDownloader() = default;
    IStreamDownloader(const IStreamDownloader&) = default;
    IStreamDownloader& operator=(const IStreamDownloader&) = default;
};

} // namespace lmp::core
