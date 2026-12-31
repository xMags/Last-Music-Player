#pragma once

#include <QString>

namespace lmp::core {

// Whether the drive of `path` is there: false for a USB drive that is not
// plugged in, say. The file and its folders may be missing. Asks the disk.
[[nodiscard]] bool isDriveConnected(const QString& path);

} // namespace lmp::core
