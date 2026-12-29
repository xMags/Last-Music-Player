#include "ui/images/CoverResize.h"

#include <QRgb>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

#if defined(Q_PROCESSOR_X86_64)
#include <emmintrin.h>
#endif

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

void reduceRow(const QRgb* source, const std::vector<Taps>& taps, float* target);

// Add each source row to the destination rows it contributes to, in source
// order. This keeps the same rounding as two full passes with just one
// intermediate row, even for a very tall picture.
[[nodiscard]] Plane reduce(const QImage& source, QSize size)
{
    const auto horizontal = lanczosTaps(source.width(), size.width());
    const auto vertical = lanczosTaps(source.height(), size.height());
    Plane out(size.width(), size.height());
    std::vector<float> row(static_cast<std::size_t>(size.width()) * kChannels);
    int firstTarget = 0;

    for (int y = 0; y < source.height(); ++y) {
        // Qt returns a row of QRgb pixels as bytes.
        reduceRow(reinterpret_cast<const QRgb*>(source.constScanLine(y)), horizontal, row.data());

        // The filter windows move down together. A finished row is never
        // needed again, and later rows cannot start before this one.
        for (int targetY = firstTarget; targetY < out.height; ++targetY) {
            const Taps& tap = vertical[static_cast<std::size_t>(targetY)];
            if (tap.first > y) {
                break;
            }
            const auto offset = static_cast<std::size_t>(y - tap.first);
            if (offset >= tap.weights.size()) {
                firstTarget = targetY + 1;
                continue;
            }
            const float weight = tap.weights[offset];
            float* target = out.pixel(0, targetY);
            for (std::size_t i = 0; i < row.size(); ++i) {
                target[i] += weight * row[i];
            }
        }
    }
    return out;
}

void reduceRow(const QRgb* source, const std::vector<Taps>& taps, float* target)
{
    for (const Taps& tap : taps) {
#if defined(Q_PROCESSOR_X86_64)
        // SSE2 is part of x64. Accumulate all four channels in parallel
        // without changing the order of the samples within a channel.
        __m128 sum = _mm_setzero_ps();
        for (std::size_t k = 0; k < tap.weights.size(); ++k) {
            const QRgb pixel = source[static_cast<std::size_t>(tap.first) + k];
            const __m128i bytes = _mm_cvtsi32_si128(std::bit_cast<int>(pixel));
            const __m128i words = _mm_unpacklo_epi8(bytes, _mm_setzero_si128());
            const __m128 channels = _mm_cvtepi32_ps(_mm_unpacklo_epi16(words, _mm_setzero_si128()));
            sum = _mm_add_ps(sum, _mm_mul_ps(channels, _mm_set1_ps(tap.weights[k])));
        }
        // QRgb's bytes on x64 are BGRA. Plane stores RGBA.
        _mm_storeu_ps(target, _mm_shuffle_ps(sum, sum, _MM_SHUFFLE(3, 0, 1, 2)));
#else
        float sum[kChannels] = {};
        for (std::size_t k = 0; k < tap.weights.size(); ++k) {
            const QRgb value = source[static_cast<std::size_t>(tap.first) + k];
            const float weight = tap.weights[k];
            sum[0] += weight * static_cast<float>(qRed(value));
            sum[1] += weight * static_cast<float>(qGreen(value));
            sum[2] += weight * static_cast<float>(qBlue(value));
            sum[3] += weight * static_cast<float>(qAlpha(value));
        }
        std::copy_n(sum, kChannels, target);
#endif
        target += kChannels;
    }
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

// Keep only the horizontally blurred rows needed for the current mask.
// A row is blurred before its original pixels are sharpened in place.
void blurRow(const Plane& plane, int y, const std::vector<float>& kernel, float* target)
{
    const int radius = static_cast<int>(kernel.size() / 2);
    for (int x = 0; x < plane.width; ++x) {
        float sum[kAlpha] = {};
        for (int i = -radius; i <= radius; ++i) {
            const float* source = plane.pixel(std::clamp(x + i, 0, plane.width - 1), y);
            const float weight = kernel[static_cast<std::size_t>(i + radius)];
            for (std::size_t c = 0; c < kAlpha; ++c) {
                sum[c] += weight * source[c];
            }
        }
        std::copy_n(sum, kAlpha, target);
        target += kChannels;
    }
}

void sharpen(Plane& plane, const CoverSharpening& sharpening)
{
    if (sharpening.amount <= 0.0 || sharpening.radius <= 0.0) {
        return;
    }
    const auto kernel = gaussianKernel(sharpening.radius);
    const int radius = static_cast<int>(kernel.size() / 2);
    const auto amount = static_cast<float>(sharpening.amount);
    const auto threshold = static_cast<float>(sharpening.threshold);

    Plane rows(plane.width, std::min(plane.height, static_cast<int>(kernel.size())));
    std::vector<float> soft(static_cast<std::size_t>(plane.width) * kChannels);
    int nextRow = 0;

    for (int y = 0; y < plane.height; ++y) {
        while (nextRow < plane.height && nextRow <= y + radius) {
            blurRow(plane, nextRow, kernel, rows.pixel(0, nextRow % rows.height));
            ++nextRow;
        }

        std::fill(soft.begin(), soft.end(), 0.0F);
        for (int i = -radius; i <= radius; ++i) {
            const int sourceY = std::clamp(y + i, 0, plane.height - 1);
            const float* source = rows.pixel(0, sourceY % rows.height);
            const float weight = kernel[static_cast<std::size_t>(i + radius)];
            for (std::size_t k = 0; k < soft.size(); ++k) {
                soft[k] += weight * source[k];
            }
        }

        for (int x = 0; x < plane.width; ++x) {
            float* value = plane.pixel(x, y);
            const std::size_t start = static_cast<std::size_t>(x) * kChannels;
            for (std::size_t c = 0; c < kAlpha; ++c) {
                const float difference = value[c] - soft[start + c];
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
    // RGB32 is already opaque, so its channels are premultiplied.
    const QImage source = image.format() == QImage::Format_RGB32
        ? image
        : image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    Plane reduced = reduce(source, covering);
    sharpen(reduced, sharpening);
    return toImage(reduced);
}

} // namespace lmp::ui
