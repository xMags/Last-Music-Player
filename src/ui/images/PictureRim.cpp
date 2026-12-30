#include "ui/images/PictureRim.h"

#include <QHash>
#include <QList>
#include <QRgb>

#include <algorithm>
#include <cstdlib>

namespace lmp::ui {

namespace {

constexpr int SampleSide = 32;
constexpr int RimWidth = 3;
// How far apart two shades of one colour may lie, in each channel.
constexpr int SameColourReach = 28;
// How much more a strong colour counts than a grey one.
constexpr double StrengthBonus = 1.5;
constexpr int OpaqueAlpha = 128;

struct ColourSum {
    double red = 0;
    double green = 0;
    double blue = 0;
    int count = 0;

    void add(QRgb pixel)
    {
        red += qRed(pixel);
        green += qGreen(pixel);
        blue += qBlue(pixel);
        ++count;
    }

    [[nodiscard]] QRgb average() const
    {
        return qRgb(static_cast<int>(red / count), static_cast<int>(green / count), static_cast<int>(blue / count));
    }

    [[nodiscard]] double weight() const
    {
        const QRgb colour = average();
        const auto [least, most] = std::minmax({qRed(colour), qGreen(colour), qBlue(colour)});
        return count * (1 + StrengthBonus * (most - least) / 255.0);
    }
};

[[nodiscard]] QList<QRgb> rimPixels(const QImage& picture)
{
    const QImage small = picture.scaled(SampleSide, SampleSide, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_ARGB32);
    QList<QRgb> pixels;
    for (int y = 0; y < small.height(); ++y) {
        for (int x = 0; x < small.width(); ++x) {
            const int fromSide = std::min({x, y, small.width() - 1 - x, small.height() - 1 - y});
            const QRgb pixel = small.pixel(x, y);
            if (fromSide < RimWidth && qAlpha(pixel) >= OpaqueAlpha) {
                pixels.append(pixel);
            }
        }
    }
    return pixels;
}

// Colours that lie close together share a group.
[[nodiscard]] QRgb groupOf(QRgb pixel)
{
    return qRgb(qRed(pixel) >> 5, qGreen(pixel) >> 5, qBlue(pixel) >> 5);
}

[[nodiscard]] QRgb leadingColour(const QList<QRgb>& pixels)
{
    QHash<QRgb, ColourSum> groups;
    for (const QRgb pixel : pixels) {
        groups[groupOf(pixel)].add(pixel);
    }
    const auto leading = std::ranges::max_element(groups, {}, &ColourSum::weight);
    return leading->average();
}

[[nodiscard]] bool isNear(QRgb pixel, QRgb colour)
{
    return std::abs(qRed(pixel) - qRed(colour)) <= SameColourReach
        && std::abs(qGreen(pixel) - qGreen(colour)) <= SameColourReach
        && std::abs(qBlue(pixel) - qBlue(colour)) <= SameColourReach;
}

} // namespace

QColor pictureRimColour(const QImage& picture)
{
    if (picture.isNull()) {
        return {};
    }
    const QList<QRgb> pixels = rimPixels(picture);
    if (pixels.isEmpty()) {
        return {};
    }

    const QRgb leading = leadingColour(pixels);
    ColourSum shades;
    for (const QRgb pixel : pixels) {
        if (isNear(pixel, leading)) {
            shades.add(pixel);
        }
    }
    return QColor(shades.count > 0 ? shades.average() : leading);
}

} // namespace lmp::ui
