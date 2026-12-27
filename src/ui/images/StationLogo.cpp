#include "ui/images/StationLogo.h"

#include "ui/images/CoverResize.h"

#include <QColor>
#include <QPainter>

#include <algorithm>

namespace lmp::ui {

namespace {

constexpr int kSmallestSide = 120;
constexpr double kMostStretched = 1.2;
// Kept free around a see-through logo, as a share of its longer side: a cover's round
// corners would cut into it.
constexpr double kMargin = 0.12;

constexpr QRgb kLightGround = 0xFFFFFFFF;
constexpr QRgb kDarkGround = 0xFF1C1F2B;
// From here on a logo would be lost on the light ground.
constexpr double kPaleLightness = 215;
constexpr int kSampleSide = 32;
constexpr int kSeeThrough = 250;

struct Ground {
    QRgb colour = kLightGround;
    bool isBehindLogo = false;
};

// A small copy is enough to tell: how much shows through, and how light the rest is.
[[nodiscard]] Ground groundFor(const QImage& logo)
{
    const QImage sample = logo.scaled(kSampleSide, kSampleSide, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_ARGB32);
    double solid = 0;
    double lightness = 0;
    bool isSeeThrough = false;
    for (int y = 0; y < sample.height(); ++y) {
        for (int x = 0; x < sample.width(); ++x) {
            const QRgb pixel = sample.pixel(x, y);
            isSeeThrough = isSeeThrough || qAlpha(pixel) < kSeeThrough;
            solid += qAlpha(pixel);
            lightness += static_cast<double>(qAlpha(pixel)) * qGray(pixel);
        }
    }

    if (!isSeeThrough) {
        return {.colour = sample.pixel(0, 0), .isBehindLogo = false};
    }
    const bool isPale = solid > 0 && lightness / solid > kPaleLightness;
    return {.colour = isPale ? kDarkGround : kLightGround, .isBehindLogo = true};
}

} // namespace

QImage stationLogo(const QImage& picture, QSize fit)
{
    const int longer = std::max(picture.width(), picture.height());
    const int shorter = std::min(picture.width(), picture.height());
    if (shorter < kSmallestSide || longer > shorter * kMostStretched) {
        return {};
    }

    const Ground ground = groundFor(picture);
    if (!ground.isBehindLogo && longer == shorter) {
        return shrinkCover(picture, fit);
    }

    const int margin = ground.isBehindLogo ? qRound(longer * kMargin) : 0;
    const int side = longer + 2 * margin;
    QImage cover(side, side, QImage::Format_ARGB32_Premultiplied);
    cover.fill(QColor(ground.colour));
    QPainter painter(&cover);
    painter.drawImage((side - picture.width()) / 2, (side - picture.height()) / 2, picture);
    painter.end();
    return shrinkCover(cover, fit);
}

} // namespace lmp::ui
