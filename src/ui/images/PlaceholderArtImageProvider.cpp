#include "ui/images/PlaceholderArtImageProvider.h"

#include <QColor>
#include <QFile>
#include <QPainter>
#include <QRadialGradient>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>
#include <optional>

#include "ui/images/ArtworkList.h"
#include "ui/images/CountryPictures.h"
#include "ui/images/CoverResize.h"
#include "ui/images/RadioArt.h"

namespace lmp::ui {

namespace {

constexpr int kDefaultSide = 200;
constexpr QLatin1StringView kCoverFolder{"covers/"};
constexpr QLatin1StringView kArtistFolder{"artists/"};
constexpr QLatin1StringView kGenreFolder{"genres/"};
constexpr QLatin1StringView kObjectFolder{"objects/"};
constexpr QLatin1StringView kRaisedObjectFolder{"raised-objects/"};
constexpr QLatin1StringView kCutOutFolder{"cut-outs/"};
constexpr QLatin1StringView kTileFolder{"tiles/"};
constexpr QLatin1StringView kNarrowTileFolder{"narrow-tiles/"};
constexpr QLatin1StringView kBandFolder{"bands/"};
constexpr QLatin1StringView kPageFolder{"pages/"};
constexpr QLatin1StringView kCityFolder{"cities/"};
constexpr QLatin1StringView kCountryFolder{"countries/"};
constexpr QLatin1StringView kPlaylistFolder{"mixes/"};
constexpr QLatin1StringView kSpotFolder{"spots/"};
constexpr QLatin1StringView kAccentFolder{"accents/"};
constexpr QLatin1StringView kAnyCityPicture{"any-city"};
constexpr QLatin1StringView kRadioFolder{"radio/"};

// How much of its square a radio fills, and where the light behind it is.
constexpr double kRadioShare = 0.78;
constexpr QPointF kRadioGlow{0.5, 0.45};

// The same for an object, whose glow fades in two steps.
constexpr double kObjectShare = 0.82;
constexpr QPointF kObjectGlow{0.5, 0.46};
constexpr double kObjectGlowHalfway = 0.5;
constexpr double kObjectGlowEnd = 0.85;
constexpr float kMiddleShareHalfway = 0.41F;
// How far up an object goes for a name under it, in shares of its own height.
constexpr double kObjectRaise = 0.09;
// Of what a wide place cuts off a country's picture, the share at its top: the sights reach
// up there, while the foot is water.
constexpr double kCountryCutAbove = 0.1;
// Of the accent that stands in for a picture in its colour.
constexpr int kPlainAccentAlpha = 31;

// Where the object and its glow are on a browse tile, in the tile's own pixels. Distances
// across are from its right edge.
struct TileLayout {
    double height;
    double objectSide;
    double objectTop;
    double objectRight;
    QPointF glow;
    double glowRadius;
};
constexpr TileLayout kTile{
    .height = 104, .objectSide = 122, .objectTop = -9, .objectRight = -2, .glow = {54, 47}, .glowRadius = 156};
// With the name above the object.
constexpr TileLayout kNarrowTile{
    .height = 104, .objectSide = 84, .objectTop = 30, .objectRight = -2, .glow = {38, 88}, .glowRadius = 92};
// Across the top of a topic's page.
constexpr TileLayout kBand{
    .height = 168, .objectSide = 196, .objectTop = -14, .objectRight = 26, .glow = {140, 76}, .glowRadius = 440};

// The square picture of a page, which fades out towards its start and its foot.
constexpr TileLayout kPage{
    .height = 100, .objectSide = 58, .objectTop = 14, .objectRight = 17, .glow = {46, 44}, .glowRadius = 69};

// The part of `id` after `folder`, only when it is one of `names`: nothing else is read.
[[nodiscard]] std::optional<QString> nameIn(QLatin1StringView folder, const QString& id, const QStringList& names)
{
    if (!id.startsWith(folder)) {
        return std::nullopt;
    }
    const QString name = id.sliced(folder.size());
    return names.contains(name) ? std::optional(name) : std::nullopt;
}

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

[[nodiscard]] QImage readCountry(const QString& code, const QSize& fit)
{
    const QImage picture = readPicture(countryPicture(code), fit);
    if (picture.isNull() || fit.isEmpty()) {
        return picture;
    }
    const QSize shown = fit.scaled(picture.size(), Qt::KeepAspectRatio);
    const QSize cut = picture.size() - shown;
    return picture.copy(QRect(QPoint(cut.width() / 2, qRound(cut.height() * kCountryCutAbove)), shown));
}

[[nodiscard]] QImage readRadio(const QString& radio, const QSize& fit)
{
    return readPicture(QStringLiteral("radios/") + radio, fit);
}

// A light around `centre` (in shares of the square) that ends at the farthest corner.
[[nodiscard]] QRadialGradient glowIn(const QSize& size, const QPointF& centre)
{
    const QPointF glow(size.width() * centre.x(), size.height() * centre.y());
    return QRadialGradient(glow, std::hypot(glow.x(), size.height() - glow.y()));
}

[[nodiscard]] QImage drawnOn(const QRadialGradient& light, const QImage& picture, const QSize& size, double raise = 0)
{
    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    painter.fillRect(image.rect(), light);
    const int top = (size.height() - picture.height()) / 2 - qRound(picture.height() * raise);
    painter.drawImage((size.width() - picture.width()) / 2, top, picture);
    return image;
}

[[nodiscard]] QImage drawnRadio(const RadioLook& look, const QSize& size)
{
    const RadioColours colours = radioColoursOf(look);
    QRadialGradient light = glowIn(size, kRadioGlow);
    light.setColorAt(0, colours.middle);
    light.setColorAt(1, colours.edge);
    const QImage radio = readRadio(look.radio, size * kRadioShare);
    return radio.isNull() ? QImage() : drawnOn(light, radio, size);
}

[[nodiscard]] QColor mixed(const QColor& colour, const QColor& other, float share)
{
    const auto channel = [share](float first, float second) { return first * share + second * (1.0F - share); };
    return QColor::fromRgbF(channel(colour.redF(), other.redF()), channel(colour.greenF(), other.greenF()),
                            channel(colour.blueF(), other.blueF()));
}

[[nodiscard]] QImage drawnObject(const QString& object, const QSize& size, double raise = 0)
{
    const ArtworkList::ObjectColours colours = ArtworkList::shared().coloursOf(object);
    QRadialGradient light = glowIn(size, kObjectGlow);
    light.setColorAt(0, colours.middle);
    light.setColorAt(kObjectGlowHalfway, mixed(colours.middle, colours.edge, kMiddleShareHalfway));
    light.setColorAt(kObjectGlowEnd, colours.edge);
    const QImage picture = readPicture(kObjectFolder + object, size * kObjectShare);
    return picture.isNull() ? QImage() : drawnOn(light, picture, size, raise);
}

// The object with nothing behind it. A build without it shows nothing: its place is on
// another picture.
[[nodiscard]] QImage cutOut(const QString& object, const QSize& size)
{
    QImage picture = readPicture(kObjectFolder + object, size);
    if (picture.isNull()) {
        picture = QImage(size, QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::transparent);
    }
    return picture;
}

// What a tile shows: a picture by its path, on its own colours.
struct TilePicture {
    QString path;
    QColor edge;
    QColor middle;
};

// An object by its name, or a radio as "radio/<name>"; nothing for any other.
[[nodiscard]] std::optional<TilePicture> tilePictureOf(const QString& tileObject)
{
    if (const std::optional<QString> radio = nameIn(kRadioFolder, tileObject, radioNames())) {
        const RadioColours colours = radioColoursOf({.radio = *radio});
        return TilePicture{QStringLiteral("radios/") + *radio, colours.edge, colours.middle};
    }
    if (!ArtworkList::shared().objects().contains(tileObject)) {
        return std::nullopt;
    }
    const ArtworkList::ObjectColours colours = ArtworkList::shared().coloursOf(tileObject);
    return TilePicture{kObjectFolder + tileObject, colours.edge, colours.middle};
}

[[nodiscard]] std::optional<TilePicture> tilePictureIn(QLatin1StringView folder, const QString& id)
{
    return id.startsWith(folder) ? tilePictureOf(id.sliced(folder.size())) : std::nullopt;
}

// The end of a tile that its glow reaches; the rest of the tile has the glow's last colour.
[[nodiscard]] QImage drawnTile(const TilePicture& picture, const QSize& size, const TileLayout& layout)
{
    const double scale = size.height() / layout.height;
    QRadialGradient light(QPointF(size.width() - layout.glow.x() * scale, layout.glow.y() * scale),
                          layout.glowRadius * scale);
    light.setColorAt(0, picture.middle);
    light.setColorAt(kObjectGlowHalfway, mixed(picture.middle, picture.edge, kMiddleShareHalfway));
    light.setColorAt(1, picture.edge);

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    painter.fillRect(image.rect(), light);
    const int side = qRound(layout.objectSide * scale);
    const QRect place(size.width() - side - qRound(layout.objectRight * scale), qRound(layout.objectTop * scale), side,
                      side);
    // On a very dense screen the place is larger than the picture.
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.drawImage(place, readPicture(picture.path, place.size()));
    return image;
}

// The id is "accents/<name>/<rrggbb>".
[[nodiscard]] QImage drawnInAccent(const QString& id, const QSize& size)
{
    const qsizetype slash = id.lastIndexOf(QLatin1Char('/'));
    const QColor accent = QColor::fromString(QLatin1Char('#') + id.sliced(slash + 1));
    const std::optional<QString> layer = nameIn(kAccentFolder, id.first(slash), ArtworkList::shared().accentLayers());
    if (!layer || !accent.isValid()) {
        return {};
    }

    const QImage picture = readPicture(kAccentFolder + *layer, size);
    if (picture.isNull()) {
        QImage tint(size, QImage::Format_ARGB32_Premultiplied);
        tint.fill(QColor(accent.red(), accent.green(), accent.blue(), kPlainAccentAlpha));
        return tint;
    }
    QImage image(picture.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(accent);
    QPainter(&image).drawImage(0, 0, picture);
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

// The picture an id stands for: nothing for an unknown id, and an empty one when this
// build does not have it.
[[nodiscard]] std::optional<QImage> finishedPicture(const QString& id, const QSize& size)
{
    if (const std::optional<RadioLook> look = radioLookIn(id)) {
        return drawnRadio(*look, size);
    }
    if (const std::optional<QString> radio = nameIn(kRadioFolder, id, radioNames())) {
        return readRadio(*radio, size);
    }
    const ArtworkList& list = ArtworkList::shared();
    if (const std::optional<QString> object = nameIn(kObjectFolder, id, list.objects())) {
        return drawnObject(*object, size);
    }
    if (const std::optional<QString> object = nameIn(kRaisedObjectFolder, id, list.objects())) {
        return drawnObject(*object, size, kObjectRaise);
    }
    if (const std::optional<QString> object = nameIn(kCutOutFolder, id, list.objects())) {
        return cutOut(*object, size);
    }
    if (const std::optional<TilePicture> picture = tilePictureIn(kTileFolder, id)) {
        return drawnTile(*picture, size, kTile);
    }
    if (const std::optional<TilePicture> picture = tilePictureIn(kNarrowTileFolder, id)) {
        return drawnTile(*picture, size, kNarrowTile);
    }
    if (const std::optional<TilePicture> picture = tilePictureIn(kBandFolder, id)) {
        return drawnTile(*picture, size, kBand);
    }
    if (const std::optional<TilePicture> picture = tilePictureIn(kPageFolder, id)) {
        return drawnTile(*picture, size, kPage);
    }
    if (const std::optional<QString> country = nameIn(kCountryFolder, id, countriesWithPicture())) {
        return readCountry(*country, size);
    }
    if (nameIn(kArtistFolder, id, list.artists()) || nameIn(kGenreFolder, id, list.genreCovers())
        || nameIn(kCityFolder, id, list.cities()) || nameIn(kPlaylistFolder, id, list.playlistCovers())
        || nameIn(kSpotFolder, id, list.spots())) {
        return readPicture(id, size);
    }
    return std::nullopt;
}

// The flat cover for a picture that this build does not have (LMP_ARTWORK_DIR).
[[nodiscard]] QImage drawnInstead(const QString& id, const QSize& size)
{
    return drawnSvg(readDrawing(kCoverFolder + ArtworkList::shared().coverFor(id)), size);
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
    if (id.startsWith(kAccentFolder)) {
        return drawnInAccent(id, size);
    }

    const std::optional<QImage> picture = finishedPicture(id, size);
    if (!picture) {
        return drawnSvg(svgFor(id), size);
    }
    return picture->isNull() ? drawnInstead(id, size) : *picture;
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

QString PlaceholderArtImageProvider::pageSource(const QString& tileObject)
{
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kPageFolder, tileObject);
}

QColor PlaceholderArtImageProvider::pageColour(const QString& tileObject)
{
    const ArtworkList::ObjectColours colours = ArtworkList::shared().coloursOf(tileObject);
    return mixed(colours.middle, colours.edge, 0.5F);
}

QString PlaceholderArtImageProvider::radioSource(const QString& radio)
{
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kRadioFolder, radio);
}

QColor PlaceholderArtImageProvider::tileColour(const QString& tileObject)
{
    const std::optional<TilePicture> picture = tilePictureOf(tileObject);
    return picture ? picture->edge : ArtworkList::shared().coloursOf(tileObject).edge;
}

QString PlaceholderArtImageProvider::cutOutSource(const QString& object)
{
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kCutOutFolder, object);
}

QString PlaceholderArtImageProvider::genreSource(const QString& genre)
{
    const ArtworkList::GenreArt& art = ArtworkList::shared().genreFor(genre);
    return art.cover.isEmpty() ? QStringLiteral("image://%1/%2%3").arg(ProviderId, kObjectFolder, art.object)
                               : QStringLiteral("image://%1/%2%3").arg(ProviderId, kGenreFolder, art.cover);
}

QString PlaceholderArtImageProvider::playlistSource(const QString& cover)
{
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kPlaylistFolder, cover);
}

QString PlaceholderArtImageProvider::countrySource(const QString& code)
{
    if (countryPicture(code).isEmpty()) {
        return QStringLiteral("image://%1/%2%3").arg(ProviderId, kCityFolder, kAnyCityPicture);
    }
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kCountryFolder, code);
}

QString PlaceholderArtImageProvider::accentSource(QLatin1StringView name, const QColor& accent)
{
    return QStringLiteral("image://%1/%2%3/%4").arg(ProviderId, kAccentFolder, name, accent.name().sliced(1));
}

QString PlaceholderArtImageProvider::chartSource(const core::catalog::ChartDescriptor& chart, ChartPlace place)
{
    const ArtworkList& list = ArtworkList::shared();
    if (chart.ref.kind == core::catalog::ChartKind::Genre) {
        const QLatin1StringView folder = place == ChartPlace::Card ? kRaisedObjectFolder : kObjectFolder;
        return QStringLiteral("image://%1/%2%3").arg(ProviderId, folder, list.genreFor(chart.name).object);
    }

    if (chart.ref.kind == core::catalog::ChartKind::City) {
        const QString city = list.cityFor(chart.name);
        return QStringLiteral("image://%1/%2%3").arg(ProviderId, kCityFolder, city.isEmpty() ? QString(kAnyCityPicture) : city);
    }

    // Any other chart is the whole region's.
    const QString listed = core::catalog::resourceTypeName(chart.ref.resourceType);
    return QStringLiteral("image://%1/%2").arg(ProviderId, list.regionChartPicture(listed));
}

QByteArray PlaceholderArtImageProvider::svgFor(const QString& id)
{
    return nameIn(kCoverFolder, id, ArtworkList::shared().covers()) ? readDrawing(id) : QByteArray();
}

} // namespace lmp::ui
