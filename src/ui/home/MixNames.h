#pragma once

#include <QString>

namespace lmp::core {
struct HomeMix;
}

namespace lmp::ui {

// How a generated mix is named wherever it shows: one made from a genre goes by the
// genre's name, under the label "Daily mix"; any other by its title, without a label.
struct MixNames {
    QString label;
    QString title;
};

[[nodiscard]] MixNames namesOf(const core::HomeMix& mix);

} // namespace lmp::ui
