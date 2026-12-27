#include "ui/images/PlaceholderArtImageProvider.h"

#include <QColor>
#include <QFile>
#include <QPainter>
#include <QRadialGradient>
#include <QSvgRenderer>

#include <cmath>

#include "ui/images/ArtworkList.h"
#include "ui/images/CoverResize.h"
#include "ui/images/RadioArt.h"

namespace lmp::ui {

namespace {

constexpr int kDefaultSide = 200;
constexpr QLatin1StringView kCoverFolder{"covers/"};
constexpr QLatin1StringView kArtistFolder{"artists/"};
constexpr QLatin1StringView kRadioFolder{"radio/"};

// How much of its square a radio fills, and where the light behind it is.
constexpr double kRadioShare = 0.78;
constexpr QPointF kRadioGlow{0.5, 0.45};

[[nodiscard]] QByteArray readDrawing(const QString& path)
{
    QFile file(QStringLiteral(":/placeholderart/%1.svg").arg(path));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// A finished picture by its path below ":/placeholderart".
[[nodiscard]] QImage readPicture(const QString& path, const QSize& fit)
{
    return shrinkCover(QImage(QStringLiteral(":/placeholderart/%1.webp").arg(path)), fit);
}

[[nodiscard]] QImage readRadio(const QString& radio, const QSize& fit)
{
    return readPicture(QStringLiteral("radios/") + radio, fit);
}

[[nodiscard]] QImage drawnRadio(const RadioLook& look, const QSize& size)
{
    const RadioColours colours = radioColoursOf(look);
    const QPointF glow(size.width() * kRadioGlow.x(), size.height() * kRadioGlow.y());
    // To the farthest corner.
    QRadialGradient light(glow, std::hypot(glow.x(), size.height() - glow.y()));
    light.setColorAt(0, colours.middle);
    light.setColorAt(1, colours.edge);

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    painter.fillRect(image.rect(), light);
    const QImage radio = readRadio(look.radio, size * kRadioShare);
    painter.drawImage((size.width() - radio.width()) / 2, (size.height() - radio.height()) / 2, radio);
    return image;
}

[[nodiscard]] QImage drawnSvg(const QByteArray& svg, const QSize& size)
{
    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) {
        return {};
    }

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter);
    return image;
}

} // namespace

PlaceholderArtImageProvider::PlaceholderArtImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage PlaceholderArtImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize)
{
    const QImage image = draw(id, requestedSize.isEmpty() ? QSize(kDefaultSide, kDefaultSide) : requestedSize);
    if (size != nullptr) {
        *size = image.size();
    }
    return image;
}

QImage PlaceholderArtImageProvider::draw(const QString& id, const QSize& size)
{
    if (const std::optional<RadioLook> look = radioLookIn(id)) {
        return drawnRadio(*look, size);
    }
    if (id.startsWith(kRadioFolder)) {
        const QString radio = id.sliced(kRadioFolder.size());
        return radioNames().contains(radio) ? readRadio(radio, size) : QImage();
    }
    if (id.startsWith(kArtistFolder)) {
        const bool isKnownArtist = ArtworkList::shared().artists().contains(id.sliced(kArtistFolder.size()));
        return isKnownArtist ? readPicture(id, size) : QImage();
    }
    return drawnSvg(svgFor(id), size);
}

QString PlaceholderArtImageProvider::sourceFor(const QString& artworkId, bool person)
{
    if (const std::optional<RadioLook> look = radioLookIn(artworkId)) {
        return QStringLiteral("image://%1/%2").arg(ProviderId, radioPictureId(*look));
    }

    const ArtworkList& list = ArtworkList::shared();
    return person ? QStringLiteral("image://%1/%2%3").arg(ProviderId, kArtistFolder, list.artistFor(artworkId))
                  : QStringLiteral("image://%1/%2%3").arg(ProviderId, kCoverFolder, list.coverFor(artworkId));
}

QString PlaceholderArtImageProvider::radioSource(const QString& radio)
{
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kRadioFolder, radio);
}

QByteArray PlaceholderArtImageProvider::svgFor(const QString& id)
{
    const bool isKnownCover =
        id.startsWith(kCoverFolder) && ArtworkList::shared().covers().contains(id.sliced(kCoverFolder.size()));
    return isKnownCover ? readDrawing(id) : QByteArray();
}

} // namespace lmp::ui
