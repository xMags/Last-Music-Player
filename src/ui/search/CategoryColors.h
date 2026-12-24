#pragma once

#include <QColor>
#include <QtGlobal>

#include <iterator>

namespace lmp::ui {

// The colours of category tiles, in turn.
[[nodiscard]] inline QColor categoryColor(qsizetype index)
{
    constexpr QRgb colors[] = {0xFFF0806A, 0xFF8B7BE8, 0xFF00A7C4, 0xFF1F9D6B,
                               0xFFD4A03C, 0xFFC96FA8, 0xFF5B8DEF, 0xFF7A9E4F};
    return QColor::fromRgba(colors[static_cast<std::size_t>(index) % std::size(colors)]);
}

} // namespace lmp::ui
