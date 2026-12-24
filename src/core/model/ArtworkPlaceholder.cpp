#include "core/model/ArtworkPlaceholder.h"

#include <algorithm>

#include <QChar>
#include <QStringList>

#include <cstdint>

namespace lmp::core {

namespace {

[[nodiscard]] std::uint32_t hashOf(const QString& id)
{
    std::uint32_t hash = 0;
    for (const QChar unit : id) {
        // Unsigned arithmetic wraps at 32 bits, like `>>> 0` does.
        hash = hash * 31U + unit.unicode();
    }
    return hash;
}

// The first character of `text` whole: a character outside the basic plane
// (most emoji) is two UTF-16 units, and half of one draws as a box.
[[nodiscard]] QString firstCharacter(const QString& text)
{
    if (text.size() >= 2 && text.at(0).isHighSurrogate() && text.at(1).isLowSurrogate()) {
        return text.left(2);
    }
    return text.left(1);
}

} // namespace

int ArtworkPlaceholder::gradientIndexForId(const QString& id, int gradientCount)
{
    if (gradientCount <= 0) {
        return 0;
    }
    return static_cast<int>(hashOf(id) % static_cast<std::uint32_t>(gradientCount));
}

int ArtworkPlaceholder::drawingIndexForId(const QString& id, int gradientCount, int drawingCount)
{
    if (gradientCount <= 0 || drawingCount <= 0) {
        return 0;
    }
    const std::uint32_t remainingHash = hashOf(id) / static_cast<std::uint32_t>(gradientCount);
    return static_cast<int>(remainingHash % static_cast<std::uint32_t>(drawingCount));
}

QString ArtworkPlaceholder::initialsFor(const QString& name)
{
    const QStringList words = name.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (words.isEmpty()) {
        return QStringLiteral("L");
    }
    // The first two words' first characters. Taken before upper-casing: a
    // letter that upper-cases to two (as the sharp s does) still counts as one.
    QString initials;
    for (qsizetype index = 0; index < std::min<qsizetype>(2, words.size()); ++index) {
        initials.append(firstCharacter(words.at(index)));
    }
    return initials.toUpper();
}

} // namespace lmp::core
