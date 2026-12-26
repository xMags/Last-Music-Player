#pragma once

#include "platform/ILoudnessReader.h"

namespace lmp::platform::windows {

// Decodes through Media Foundation, so it reads what the audio player plays.
// The first ten minutes stand for a longer recording.
class WindowsLoudnessReader final : public ILoudnessReader {
public:
    [[nodiscard]] core::Result<double> measure(const QString& filePath, const std::stop_token& stop) const override;
};

} // namespace lmp::platform::windows
