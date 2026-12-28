#pragma once

#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QQuickImageResponse>
#include <QSize>
#include <QString>

#include <atomic>
#include <memory>

#include "ui/images/CoverWash.h"

namespace lmp::core::remote {
class ArtworkService;
}

namespace lmp::ui {

class StationLogoWaits;

// Serves "image://artwork/<id>" (CoverSource::Remote): the picture at the
// http(s) address the id names, fetched by core::remote::ArtworkService (the
// account relay in Account mode, the address itself otherwise) and decoded
// at the size the image asks for, on a worker thread. With CoverOutput::Wash
// (registered as "artwork-wash") it serves the picture's colour wash
// instead, and with CoverOutput::StationLogo (as "station-logo") only a
// picture good enough for a radio station's cover, given up on when it takes
// too long (StationLogoWaits). The engine owns the provider once added; the
// service must outlive the engine.
class ArtworkImageProvider final : public QQuickAsyncImageProvider {
public:
    explicit ArtworkImageProvider(core::remote::ArtworkService& service, CoverOutput output = CoverOutput::Picture);

    [[nodiscard]] QQuickImageResponse* requestImageResponse(const QString& id, const QSize& requestedSize) override;

    // The picture in `bytes`, scaled down (never up) to cover `fit` when
    // `fit` is valid. A null image when the bytes are not a picture.
    [[nodiscard]] static QImage decode(const QByteArray& bytes, QSize fit);

private:
    core::remote::ArtworkService& m_service;
    CoverOutput m_output;
    // Only for station logos. The responses use it, on the service's thread.
    std::shared_ptr<StationLogoWaits> m_logoWaits;
};

// One picture on its way. Lives on the service's thread and finishes there,
// once; the engine deletes it after that, and nothing runs for it then.
class ArtworkImageResponse final : public QQuickImageResponse {
    Q_OBJECT

public:
    // `logoWaits` limits how long a station logo is waited for; null for any other picture.
    ArtworkImageResponse(core::remote::ArtworkService& service, QString url, QSize requestedSize, CoverOutput output,
                         std::shared_ptr<StationLogoWaits> logoWaits);

    [[nodiscard]] QQuickTextureFactory* textureFactory() const override;
    [[nodiscard]] QString errorString() const override;
    // The engine no longer wants the picture; the response finishes without it.
    void cancel() override;

private:
    void start();
    // False when the logo was given up on before, which ends the response.
    [[nodiscard]] bool waitForLogo();
    void deliver(const QImage& image, const QString& error);

    core::remote::ArtworkService& m_service;
    QString m_url;
    QSize m_requestedSize;
    CoverOutput m_output;
    std::shared_ptr<StationLogoWaits> m_logoWaits;
    mutable QMutex m_lock;
    QImage m_image;
    QString m_error;
    // Set by cancel() on the engine's thread, read on this one.
    std::atomic_bool m_cancelled{false};
    // This object's thread only.
    bool m_delivered = false;
};

} // namespace lmp::ui
