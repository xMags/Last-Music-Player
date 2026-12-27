#pragma once

#include <QImage>
#include <QSize>

namespace lmp::ui {

// A radio station's own logo as a cover: square, with a plain ground behind a see-through
// one, scaled down to cover `fit`. A null image when it is too small or too far from
// square to look good as one; the station then gets a drawn radio (RadioArt).
[[nodiscard]] QImage stationLogo(const QImage& picture, QSize fit);

} // namespace lmp::ui
