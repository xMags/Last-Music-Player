#include "ui/images/CoverResize.h"

#include <QRgb>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lmp::ui {

namespace {

// Red, green, blue and alpha, premultiplied, 0 to 255, in that order.
constexpr std::size_t kChannels = 4;
constexpr std::size_t kAlpha = 3;
constexpr double kLanczosLobes = 3.0;

[[nodiscard]] double sinc(double x)
{
    if (x == 0.0) {
        return 1.0;
    }
    const double angle = std::numbers::pi * x;
    return std::sin(angle) / angle;
}

[[nodiscard]] double lanczos(double x)
{
    const double distance = std::abs(x);
    return distance < kLanczosLobes ? sinc(distance) * sinc(distance / kLanczosLobes) : 0.0;
}

// The source samples one output sample is made of: from `first`, one weight
// each, summing to 1.
struct Taps {
    int first = 0;
    std::vector<float> weights;
};

// Lanczos-3 widened by the reduction factor, so every source pixel counts
// (no aliasing); pixel centres sit at k + 0.5 on both sides. Near the edges
// the taps that would fall outside are left out and the rest renormalised.
[[nodiscard]] std::vector<Taps> lanczosTaps(int sourceLength, int targetLength)
{
    const double scale = static_cast<double>(sourceLength) / targetLength;
    const double filterScale = std::max(1.0, scale);
    const double support = kLanczosLobes * filterScale;
    std::vector<Taps> taps(static_cast<std::size_t>(targetLength));
    for (int i = 0; i < targetLength; ++i) {
        const double centre = (i + 0.5) * scale;
        const int first = std::max(0, static_cast<int>(std::floor(centre - support)));
        const int last = std::min(sourceLength - 1, static_cast<int>(std::ceil(centre + support)));
        Taps& tap = taps[static_cast<std::size_t>(i)];
        tap.first = first;
        tap.weights.reserve(static_cast<std::size_t>(last - first + 1));
        double sum = 0.0;
        for (int k = first; k <= last; ++k) {
            const double weight = lanczos((k + 0.5 - centre) / filterScale);
            tap.weights.push_back(static_cast<float>(weight));
            sum += weight;
        }
        if (sum != 0.0) {
            for (float& weight : tap.weights) {
                weight = static_cast<float>(weight / sum);
            }
        }
    }
    return taps;
}

// A picture as floats, kChannels per pixel, row by row.
struct Plane {
    int width = 0;
    int height = 0;
    std::vector<float> values;

    Plane(int planeWidth, int planeHeight)
        : width(planeWidth)
        , height(planeHeight)
        , values(static_cast<std::size_t>(planeWidth) * static_cast<std::size_t>(planeHeight) * kChannels, 0.0F)
    {
    }

    [[nodiscard]] float* pixel(int x, int y)
    {
        return values.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kChannels;
    }
    [[nodiscard]] const float* pixel(int x, int y) const
    {
        return values.data() + (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) * kChannels;
    }
};

// Each row of `source` reduced to `targetWidth`.
[[nodiscard]] Plane reduceRows(const QImage& source, int targetWidth)
{
    const std::vector<Taps> taps = lanczosTaps(source.width(), targetWidth);
    Plane out(targetWidth, source.height());
    for (int y = 0; y < source.height(); ++y) {
        // A Format_ARGB32_Premultiplied scan line is an array of QRgb; Qt
        // hands it out as bytes.
        const auto* row = reinterpret_cast<const QRgb*>(source.constScanLine(y));
        for (int x = 0; x < targetWidth; ++x) {
            const Taps& tap = taps[static_cast<std::size_t>(x)];
            float sum[kChannels] = {};
            for (std::size_t k = 0; k < tap.weights.size(); ++k) {
                const QRgb value = row[static_cast<std::size_t>(tap.first) + k];
                const float weight = tap.weights[k];
                sum[0] += weight * static_cast<float>(qRed(value));
                sum[1] += weight * static_cast<float>(qGreen(value));
                sum[2] += weight * static_cast<float>(qBlue(value));
                sum[3] += weight * static_cast<float>(qAlpha(value));
            }
            std::copy(std::begin(sum), std::end(sum), out.pixel(x, y));
        }
    }
    return out;
}

// Each column of `rows` reduced to `targetHeight`.
[[nodiscard]] Plane reduceColumns(const Plane& rows, int targetHeight)
{
    const std::vector<Taps> taps = lanczosTaps(rows.height, targetHeight);
    Plane out(rows.width, targetHeight);
    for (int y = 0; y < targetHeight; ++y) {
        const Taps& tap = taps[static_cast<std::size_t>(y)];
        float* target = out.pixel(0, y);
        for (std::size_t k = 0; k < tap.weights.size(); ++k) {
            const float weight = tap.weights[k];
            const float* source = rows.pixel(0, tap.first + static_cast<int>(k));
            const std::size_t count = static_cast<std::size_t>(rows.width) * kChannels;
            for (std::size_t i = 0; i < count; ++i) {
                target[i] += weight * source[i];
            }
        }
    }
    return out;
}

[[nodiscard]] std::vector<float> gaussianKernel(double sigma)
{
    const int radius = std::max(1, static_cast<int>(std::ceil(3.0 * sigma)));
    std::vector<float> kernel(static_cast<std::size_t>(2 * radius + 1));
    double sum = 0.0;
    for (int i = -radius; i <= radius; ++i) {
        const double weight = std::exp(-(i * i) / (2.0 * sigma * sigma));
        kernel[static_cast<std::size_t>(i + radius)] = static_cast<float>(weight);
        sum += weight;
    }
    for (float& weight : kernel) {
        weight = static_cast<float>(weight / sum);
    }
    return kernel;
}

// `plane` blurred (colour channels only) with `kernel` along one axis, the
// edge pixels repeated beyond the edges.
[[nodiscard]] Plane blurAlong(const Plane& plane, const std::vector<float>& kernel, bool horizontal)
{
    const int radius = static_cast<int>(kernel.size() / 2);
    Plane out(plane.width, plane.height);
    for (int y = 0; y < plane.height; ++y) {
        for (int x = 0; x < plane.width; ++x) {
            float* target = out.pixel(x, y);
            for (int i = -radius; i <= radius; ++i) {
                const int sx = horizontal ? std::clamp(x + i, 0, plane.width - 1) : x;
                const int sy = horizontal ? y : std::clamp(y + i, 0, plane.height - 1);
                const float* source = plane.pixel(sx, sy);
                const float weight = kernel[static_cast<std::size_t>(i + radius)];
                for (std::size_t c = 0; c < kAlpha; ++c) {
                    target[c] += weight * source[c];
                }
            }
        }
    }
    return out;
}

// Unsharp mask on the colour channels: each moves away from its blurred
// value by `amount` of the difference, where the difference exceeds the
// threshold.
void sharpen(Plane& plane, const CoverSharpening& sharpening)
{
    if (sharpening.amount <= 0.0 || sharpening.radius <= 0.0) {
        return;
    }
    const std::vector<float> kernel = gaussianKernel(sharpening.radius);
    const Plane blurred = blurAlong(blurAlong(plane, kernel, true), kernel, false);
    const auto amount = static_cast<float>(sharpening.amount);
    const auto threshold = static_cast<float>(sharpening.threshold);
    for (int y = 0; y < plane.height; ++y) {
        for (int x = 0; x < plane.width; ++x) {
            float* value = plane.pixel(x, y);
            const float* soft = blurred.pixel(x, y);
            for (std::size_t c = 0; c < kAlpha; ++c) {
                const float difference = value[c] - soft[c];
                if (std::abs(difference) > threshold) {
                    value[c] += amount * difference;
                }
            }
        }
    }
}

// Lanczos lobes and sharpening overshoot: alpha is clamped to 0..255 and
// each colour to 0..alpha, so the result is valid premultiplied colour.
[[nodiscard]] QImage toImage(const Plane& plane)
{
    QImage image(plane.width, plane.height, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < plane.height; ++y) {
        auto* row = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = 0; x < plane.width; ++x) {
            const float* value = plane.pixel(x, y);
            const int alpha = std::clamp(static_cast<int>(std::lround(value[kAlpha])), 0, 255);
            const auto channel = [alpha](float v) { return std::clamp(static_cast<int>(std::lround(v)), 0, alpha); };
            row[x] = qRgba(channel(value[0]), channel(value[1]), channel(value[2]), alpha);
        }
    }
    return image;
}

} // namespace

QImage shrinkCover(const QImage& image, QSize fit, const CoverSharpening& sharpening)
{
    if (image.isNull() || !fit.isValid() || fit.isEmpty()) {
        return image;
    }
    const QSize covering = image.size().scaled(fit, Qt::KeepAspectRatioByExpanding);
    if (covering.width() >= image.width() || covering.height() >= image.height() || covering.isEmpty()) {
        return image; // never scaled up, and not sharpened at its own size
    }
    // Weighted sums of premultiplied colour, so transparent pixels add no
    // colour of their own.
    const QImage source = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    Plane reduced = reduceColumns(reduceRows(source, covering.width()), covering.height());
    sharpen(reduced, sharpening);
    return toImage(reduced);
}

} // namespace lmp::ui
