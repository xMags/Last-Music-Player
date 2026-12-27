#include "ui/images/PlaceholderArtImageProvider.h"

#include <QColor>
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>

#include "core/model/ArtworkPlaceholder.h"
#include "ui/theme/ThemePalette.h"

namespace lmp::ui {

namespace {

constexpr int kDefaultSide = 200;
constexpr int kGradientCount = static_cast<int>(kArtworkGradientCount);
constexpr int kCoversPerGradient = 6;
constexpr QLatin1StringView kCoverFolder{"covers/"};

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

} // namespace

PlaceholderArtImageProvider::PlaceholderArtImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage PlaceholderArtImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize)
{
    const QByteArray svg = svgFor(id);
    if (svg.isEmpty()) {
        return {};
    }

    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) {
        return {};
    }

    const QSize pictureSize = requestedSize.isEmpty() ? QSize(kDefaultSide, kDefaultSide) : requestedSize;
    QImage image(pictureSize, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    renderer.render(&painter);
    painter.end();

    if (size != nullptr) {
        *size = image.size();
    }
    return image;
}

QString PlaceholderArtImageProvider::sourceFor(const QString& artworkId, bool person)
{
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
