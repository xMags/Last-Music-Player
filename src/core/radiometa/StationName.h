#pragma once

#include <QString>

namespace lmp::core::radiometa {

// A station's name as people would write it: without the sound quality, and
// with spaces and capitals where it was entered like an address
// (evergreen-tamil-radio).
[[nodiscard]] QString tidyStationName(const QString& name);

} // namespace lmp::core::radiometa
