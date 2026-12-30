#pragma once

#include <QColor>
#include <QImage>

namespace lmp::ui {

// The colour a picture has most of along its four sides, strong colours before grey ones:
// what a page takes so that the picture seems to go on in it. Invalid without a picture.
[[nodiscard]] QColor pictureRimColour(const QImage& picture);

} // namespace lmp::ui
