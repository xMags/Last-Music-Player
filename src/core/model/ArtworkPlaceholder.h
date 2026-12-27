#pragma once

#include <QString>

namespace lmp::core {

// What a cover shows while it has no picture: one of the artwork gradients
// and one of the drawings that go with it, both chosen from the item's id so
// the same item always looks the same.
struct ArtworkPlaceholder {
    // Index into a list of `gradientCount` gradients for `id`. A string hash
    // over UTF-16 code units, multiplied by 31 and wrapped to 32 bits, as the
    // other clients compute it, so an item looks the same everywhere.
    [[nodiscard]] static int gradientIndexForId(const QString& id, int gradientCount);

    // Index into a list of `drawingCount` drawings for `id`. Taken from the
    // part of the hash the gradient leaves over, so every drawing comes in
    // every gradient.
    [[nodiscard]] static int drawingIndexForId(const QString& id, int gradientCount, int drawingCount);

    // Up to two upper-case initials of a name: the first character of each
    // word, joined and cut to two. "L" for a blank name.
    [[nodiscard]] static QString initialsFor(const QString& name);
};

} // namespace lmp::core
