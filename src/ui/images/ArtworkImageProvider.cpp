#include "ui/images/ArtworkImageProvider.h"

#include "core/remote/ArtworkService.h"
#include "ui/images/CoverResize.h"
#include "ui/images/StationLogo.h"
#include "ui/images/StationLogoWaits.h"
#include "ui/player/CoverSource.h"

#include <QBuffer>
#include <QFuture>
#include <QImageReader>
#include <QMetaObject>
#include <QMutexLocker>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <optional>
#include <utility>

namespace lmp::ui {

namespace {

[[nodiscard]] QImage pictureFor(CoverOutput output, const QByteArray& bytes, QSize fit)
{
    switch (output) {
    case CoverOutput::Wash:
        return coverWash(ArtworkImageProvider::decode(bytes, {}), {.size = coverWashSize(fit)});
    case CoverOutput::StationLogo:
        return stationLogo(ArtworkImageProvider::decode(bytes, {}), fit);
    case CoverOutput::Picture:
        break;
    }
    return ArtworkImageProvider::decode(bytes, fit);
}

} // namespace

ArtworkImageProvider::ArtworkImageProvider(core::remote::ArtworkService& service, CoverOutput output)
    : m_service(service)
    , m_output(output)
    , m_logoWaits(output == CoverOutput::StationLogo ? std::make_shared<StationLogoWaits>() : nullptr)
{
}

QQuickImageResponse* ArtworkImageProvider::requestImageResponse(const QString& id, const QSize& requestedSize)
{
    const std::optional<QString> url = CoverSource::remoteUrlFromProviderId(id);
    return new ArtworkImageResponse(m_service, url.value_or(QString()), requestedSize, m_output, m_logoWaits);
}

QImage ArtworkImageProvider::decode(const QByteArray& bytes, QSize fit)
{
    QBuffer buffer;
    buffer.setData(bytes);
    if (!buffer.open(QIODevice::ReadOnly)) {
        return {};
    }
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    // Decoded at full size, then reduced by shrinkCover. Asking the reader
    // for the smaller size instead lets the JPEG decoder shrink the picture
    // itself, which measured 15-25% less fine detail at tile sizes.
    return shrinkCover(reader.read(), fit);
}

ArtworkImageResponse::ArtworkImageResponse(core::remote::ArtworkService& service, QString url, QSize requestedSize,
                                           CoverOutput output, std::shared_ptr<StationLogoWaits> logoWaits)
    : m_service(service)
    , m_url(std::move(url))
    , m_requestedSize(requestedSize)
    , m_output(output)
    , m_logoWaits(std::move(logoWaits))
{
    // The engine asks on its image thread; the service answers on its own.
    // Posted rather than called: a response the engine deletes first never
    // starts.
    moveToThread(service.thread());
    QMetaObject::invokeMethod(this, &ArtworkImageResponse::start, Qt::QueuedConnection);
}

void ArtworkImageResponse::cancel()
{
    // Called on the engine's image thread. The engine deletes a response only
    // once it has finished, so a cancelled one still finishes, on its own
    // thread like every other answer, and skips any work not yet started.
    m_cancelled.store(true);
    QMetaObject::invokeMethod(
        this, [this]() { deliver({}, QStringLiteral("cancelled")); }, Qt::QueuedConnection);
}

void ArtworkImageResponse::start()
{
    if (m_cancelled.load()) {
        return; // finished by cancel()
    }
    if (m_url.isEmpty()) {
        deliver({}, QStringLiteral("not a picture address"));
        return;
    }
    if (m_logoWaits != nullptr && !waitForLogo()) {
        return;
    }
    const QSize fit = m_requestedSize;
    const CoverOutput output = m_output;
    m_service.fetch(m_url).then(this, [this, fit, output](const core::Result<QByteArray>& bytes) {
        if (!bytes) {
            if (m_logoWaits != nullptr && bytes.failure().kind != core::FailureKind::Cancelled) {
                m_logoWaits->giveUp(m_url);
            }
            deliver({}, QStringLiteral("picture could not be fetched"));
            return;
        }
        if (m_logoWaits != nullptr) {
            m_logoWaits->forget(m_url);
        }
        if (m_cancelled.load()) {
            return; // finished by cancel(); no picture to decode for
        }
        // Decoding can take a while for a large picture: off this thread.
        QtConcurrent::run([data = bytes.value(), fit, output]() { return pictureFor(output, data, fit); })
            .then(this, [this](const QImage& image) {
                deliver(image, image.isNull() ? QStringLiteral("not a picture") : QString());
            });
    });
}

bool ArtworkImageResponse::waitForLogo()
{
    // One that came after it was given up on is there now.
    if (m_service.isCached(m_url)) {
        return true;
    }
    const std::chrono::milliseconds wait = m_logoWaits->left(m_url);
    if (wait == std::chrono::milliseconds::zero()) {
        deliver({}, QStringLiteral("the logo was given up on"));
        return false;
    }
    QTimer::singleShot(wait, this, [this]() { deliver({}, QStringLiteral("the logo took too long")); });
    return true;
}

void ArtworkImageResponse::deliver(const QImage& image, const QString& error)
{
    // Exactly once: the engine deletes the response after its first finish.
    if (m_delivered) {
        return;
    }
    m_delivered = true;
    {
        const QMutexLocker locker(&m_lock);
        m_image = image;
        m_error = error;
    }
    emit finished();
}

QQuickTextureFactory* ArtworkImageResponse::textureFactory() const
{
    const QMutexLocker locker(&m_lock);
    return QQuickTextureFactory::textureFactoryForImage(m_image);
}

QString ArtworkImageResponse::errorString() const
{
    const QMutexLocker locker(&m_lock);
    return m_error;
}

} // namespace lmp::ui
