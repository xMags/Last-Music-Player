#pragma once

#include <QString>

#include <functional>

namespace lmp::platform::windows {

// Writes Chinese characters as they are said ("你好" as "nǐ hǎo"), with the
// Unicode library that comes with Windows; the rest of the text stays. Empty
// on a Windows without that library. The function may be called on any thread.
[[nodiscard]] std::function<QString(const QString&)> chineseReading();

} // namespace lmp::platform::windows
