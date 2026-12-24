#pragma once

#include <QString>

namespace lmp::platform::windows {

// The country chosen in Windows ("IN"), or empty when it names none.
[[nodiscard]] QString userCountry();

} // namespace lmp::platform::windows
