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

} // namespace

PlaceholderArtImageProvider::PlaceholderArtImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage PlaceholderArtImageProvider::requestImage(const QString& id, QSize* size, const QSize& requestedSize)
{
    const qsizetype separator = id.lastIndexOf(QLatin1Char('/'));
    if (separator < 0) {
        return {};
    }

    bool isNumber = false;
    const int gradientIndex = id.sliced(separator + 1).toInt(&isNumber);
    const QByteArray svg = isNumber ? svgFor(id.first(separator), gradientIndex) : QByteArray();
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
    const QStringList& drawings = person ? personDrawings() : coverDrawings();
    const int gradientIndex = core::ArtworkPlaceholder::gradientIndexForId(artworkId, kGradientCount);
    const int drawingIndex = core::ArtworkPlaceholder::drawingIndexForId(artworkId, kGradientCount,
                                                                         static_cast<int>(drawings.size()));
    return QStringLiteral("image://%1/%2/%3").arg(ProviderId, drawings.at(drawingIndex)).arg(gradientIndex);
}

// The order of both lists decides which item gets which drawing.
const QStringList& PlaceholderArtImageProvider::coverDrawings()
{
    static const QStringList drawings{
        QStringLiteral("record"),  QStringLiteral("hills"), QStringLiteral("ribbons"),
        QStringLiteral("ripples"), QStringLiteral("bars"),  QStringLiteral("orbits"),
    };
    return drawings;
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

QByteArray PlaceholderArtImageProvider::svgFor(const QString& drawing, int gradientIndex)
{
    const bool isKnownDrawing = coverDrawings().contains(drawing) || personDrawings().contains(drawing);
    if (!isKnownDrawing || gradientIndex < 0 || gradientIndex >= kGradientCount) {
        return {};
    }

    QFile file(QStringLiteral(":/placeholderart/%1.svg").arg(drawing));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }

    const auto& [start, end] = artworkGradients().at(static_cast<std::size_t>(gradientIndex));
    const QColor pale = toneOf(end, kPale);
    const QColor light = toneOf(end, kLight);

    QByteArray svg = file.readAll();
    svg.replace("{start}", start.name().toLatin1());
    svg.replace("{end}", end.name().toLatin1());
    svg.replace("{pale}", pale.name().toLatin1());
    svg.replace("{light}", light.name().toLatin1());
    svg.replace("{deep}", toneOf(end, kDeep).name().toLatin1());
    svg.replace("{night}", toneOf(end, kNight).name().toLatin1());
    svg.replace("{skin}", mixed(pale, QColor(kWarmSkin), kWarmSkinShare).name().toLatin1());
    svg.replace("{skinShade}", mixed(light, QColor(kWarmSkinShade), kWarmSkinShadeShare).name().toLatin1());
    return svg;
}

} // namespace lmp::ui
