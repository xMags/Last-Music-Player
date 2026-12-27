#include "core/model/ArtworkPlaceholder.h"

#include <QChar>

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

} // namespace lmp::core
