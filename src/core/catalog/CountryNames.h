#pragma once

#include <QString>

namespace lmp::core::catalog {

// The country's name in the app's language for an upper-case region code
// ("IN"); empty for an unknown code.
[[nodiscard]] QString countryName(const QString& code);

} // namespace lmp::core::catalog
