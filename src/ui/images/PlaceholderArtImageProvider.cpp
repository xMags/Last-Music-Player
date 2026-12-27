#include "ui/images/PlaceholderArtImageProvider.h"

#include <QColor>
#include <QFile>
#include <QPainter>
#include <QRadialGradient>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>

#include "core/model/ArtworkPlaceholder.h"
#include "ui/images/CoverResize.h"
#include "ui/images/RadioArt.h"
#include "ui/theme/ThemePalette.h"

namespace lmp::ui {

namespace {

constexpr int kDefaultSide = 200;
constexpr int kGradientCount = static_cast<int>(kArtworkGradientCount);
constexpr int kCoversPerGradient = 6;
constexpr QLatin1StringView kCoverFolder{"covers/"};
constexpr QLatin1StringView kRadioFolder{"radio/"};

// How much of its square a radio fills, and where the light behind it is.
constexpr double kRadioShare = 0.78;
constexpr QPointF kRadioGlow{0.5, 0.45};

// Skin leans towards these warm tones in every gradient, so faces on the
// green and teal ones do not glow.
constexpr QRgb kWarmSkin = qRgb(0xFB, 0xE9, 0xDC);
constexpr QRgb kWarmSkinShade = qRgb(0xD9, 0xA9, 0x8C);
constexpr float kWarmSkinShare = 0.62F;
constexpr float kWarmSkinShadeShare = 0.5F;

// How a tone differs from its gradient's end colour. The hue drifts a little
// from tone to tone, so a drawing does not look like one flat colour.
struct ToneRule {
    float hueShift;
    float lightness;
    float saturationScale;
};

constexpr ToneRule kPale{0.05F, 0.90F, 1.1F};
constexpr ToneRule kLight{0.035F, 0.74F, 1.05F};
constexpr ToneRule kDeep{-0.03F, 0.25F, 0.95F};
constexpr ToneRule kNight{-0.05F, 0.13F, 0.9F};

[[nodiscard]] QColor toneOf(const QColor& base, const ToneRule& rule)
{
    const float shiftedHue = base.hslHueF() + rule.hueShift;
    const float hue = shiftedHue - std::floor(shiftedHue);
    const float saturation = std::min(1.0F, base.hslSaturationF() * rule.saturationScale);
    return QColor::fromHslF(hue, saturation, rule.lightness);
}

[[nodiscard]] QColor mixed(const QColor& color, const QColor& other, float otherShare)
{
    const float share = 1.0F - otherShare;
    return QColor::fromRgbF(color.redF() * share + other.redF() * otherShare,
                            color.greenF() * share + other.greenF() * otherShare,
                            color.blueF() * share + other.blueF() * otherShare);
}

[[nodiscard]] QByteArray readDrawing(const QString& path)
{
    QFile file(QStringLiteral(":/placeholderart/%1.svg").arg(path));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

[[nodiscard]] QImage readRadio(const QString& radio, const QSize& fit)
{
    return shrinkCover(QImage(QStringLiteral(":/placeholderart/radios/%1.webp").arg(radio)), fit);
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
    return drawnSvg(svgFor(id), size);
}

QString PlaceholderArtImageProvider::sourceFor(const QString& artworkId, bool person)
{
    if (const std::optional<RadioLook> look = radioLookIn(artworkId)) {
        return QStringLiteral("image://%1/%2").arg(ProviderId, radioPictureId(*look));
    }

    const int gradientIndex = core::ArtworkPlaceholder::gradientIndexForId(artworkId, kGradientCount);
    if (person) {
        const QStringList& people = personDrawings();
        const int personIndex = core::ArtworkPlaceholder::drawingIndexForId(artworkId, kGradientCount,
                                                                            static_cast<int>(people.size()));
        return QStringLiteral("image://%1/%2/%3").arg(ProviderId, people.at(personIndex)).arg(gradientIndex);
    }

    const int coverIndex = core::ArtworkPlaceholder::drawingIndexForId(artworkId, kGradientCount, kCoversPerGradient);
    const QString& name = coverNames().at(gradientIndex * kCoversPerGradient + coverIndex);
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kCoverFolder, name);
}

QString PlaceholderArtImageProvider::radioSource(const QString& radio)
{
    return QStringLiteral("image://%1/%2%3").arg(ProviderId, kRadioFolder, radio);
}

// Six covers for each of the artwork gradients, in its hue: the tint behind
// the player comes from the gradient and has to suit the cover. The order of
// this list and of the people decides which item gets which drawing.
const QStringList& PlaceholderArtImageProvider::coverNames()
{
    static const QStringList names{
        // Purple
        QStringLiteral("eclipse"), QStringLiteral("cat"), QStringLiteral("butterfly"),
        QStringLiteral("city"), QStringLiteral("tent"), QStringLiteral("snail"),
        // Cyan
        QStringLiteral("sailboat"), QStringLiteral("fish"), QStringLiteral("popsicle"),
        QStringLiteral("umbrella"), QStringLiteral("paper-plane"), QStringLiteral("whale"),
        // Coral
        QStringLiteral("cactus"), QStringLiteral("cherries"), QStringLiteral("volcano"),
        QStringLiteral("fox"), QStringLiteral("candle"), QStringLiteral("watermelon"),
        // Blue
        QStringLiteral("mountain"), QStringLiteral("planet"), QStringLiteral("lighthouse"),
        QStringLiteral("swallow"), QStringLiteral("doorway"), QStringLiteral("storm"),
        // Green
        QStringLiteral("forest"), QStringLiteral("snake"), QStringLiteral("avocado"),
        QStringLiteral("tennis"), QStringLiteral("turtle"), QStringLiteral("petals"),
        // Pink
        QStringLiteral("flamingo"), QStringLiteral("tulips"), QStringLiteral("eye"),
        QStringLiteral("ice-cream"), QStringLiteral("confetti"), QStringLiteral("gramophone"),
        // Amber
        QStringLiteral("orange"), QStringLiteral("coffee"), QStringLiteral("pyramids"),
        QStringLiteral("sunflower"), QStringLiteral("honeybee"), QStringLiteral("mushroom"),
        // Slate blue
        QStringLiteral("moon-phases"), QStringLiteral("owl"), QStringLiteral("bicycle"),
        QStringLiteral("lamp"), QStringLiteral("bridge"), QStringLiteral("dice"),
        // Teal
        QStringLiteral("wave"), QStringLiteral("palm"), QStringLiteral("vase"),
        QStringLiteral("mosaic"), QStringLiteral("jellyfish"), QStringLiteral("balloon"),
    };
    return names;
}

const QStringList& PlaceholderArtImageProvider::personDrawings()
{
    static const QStringList drawings{
        QStringLiteral("person-short"),
        QStringLiteral("person-headphones"),
        QStringLiteral("person-curls"),
        QStringLiteral("person-beanie"),
    };
    return drawings;
}

QByteArray PlaceholderArtImageProvider::svgFor(const QString& id)
{
    if (id.startsWith(kCoverFolder)) {
        const bool isKnownCover = coverNames().contains(id.sliced(kCoverFolder.size()));
        return isKnownCover ? readDrawing(id) : QByteArray();
    }

    const qsizetype separator = id.lastIndexOf(QLatin1Char('/'));
    if (separator < 0) {
        return {};
    }

    bool isNumber = false;
    const int gradientIndex = id.sliced(separator + 1).toInt(&isNumber);
    return isNumber ? personSvg(id.first(separator), gradientIndex) : QByteArray();
}

QByteArray PlaceholderArtImageProvider::personSvg(const QString& drawing, int gradientIndex)
{
    if (!personDrawings().contains(drawing) || gradientIndex < 0 || gradientIndex >= kGradientCount) {
        return {};
    }

    const auto& [start, end] = artworkGradients().at(static_cast<std::size_t>(gradientIndex));
    const QColor pale = toneOf(end, kPale);
    const QColor light = toneOf(end, kLight);

    QByteArray svg = readDrawing(drawing);
    svg.replace("{start}", start.name().toLatin1());
    svg.replace("{end}", end.name().toLatin1());
    svg.replace("{deep}", toneOf(end, kDeep).name().toLatin1());
    svg.replace("{night}", toneOf(end, kNight).name().toLatin1());
    svg.replace("{skin}", mixed(pale, QColor(kWarmSkin), kWarmSkinShare).name().toLatin1());
    svg.replace("{skinShade}", mixed(light, QColor(kWarmSkinShade), kWarmSkinShadeShare).name().toLatin1());
    return svg;
}

} // namespace lmp::ui
