#pragma once

#include <QImage>
#include <QSize>

namespace lmp::ui {

// How a cover is shrunk to the size it is shown at. Covers usually arrive
// at 720 to 1200 pixels and are shown at 40 to 420, so the reduction decides
// how sharp they look. Lanczos-3 keeps more fine detail than area averaging,
// and a light unsharp mask afterwards brings back the crispness every
// reduction softens. The defaults were chosen by eye on real covers at a
// tile's size at 125%: strong enough to read as crisp, light enough to add
// no halos or bring out JPEG noise.
struct CoverSharpening {
    // Standard deviation of the blur the mask is taken against, in output
    // pixels.
    double radius = 0.8;
    // How much of the difference from the blur is added back (0 = none).
    double amount = 0.6;
    // Differences of at most this many levels (of 255) are left alone, so
    // flat areas and gradients stay smooth.
    double threshold = 1.0;
};

// `image` scaled down, keeping its aspect ratio, to the smallest size that
// covers `fit` (as Qt::KeepAspectRatioByExpanding), reduced with Lanczos-3
// and then lightly sharpened. Returned as it is when `fit` is not valid or
// empty, or when it would not shrink the picture: covers are never enlarged,
// and a picture shown at its own size is not sharpened. The result is in
// Format_ARGB32_Premultiplied; transparency is kept.
//
// Thread-safe: a pure function of its arguments, called on worker threads.
[[nodiscard]] QImage shrinkCover(const QImage& image, QSize fit, const CoverSharpening& sharpening = {});

} // namespace lmp::ui
