#pragma once

#include "platform/ILoudnessReader.h"

namespace lmp::core::decoding {

// Measures the files the app decodes itself, and those the system can't
// decode; the others are left to the system. The first ten minutes stand for
// a longer recording.
class SoundFileLoudnessReader final : public platform::ILoudnessReader {
public:
    // `system` outlives this.
    explicit SoundFileLoudnessReader(const platform::ILoudnessReader& system);

    [[nodiscard]] Result<double> measure(const QString& filePath, const std::stop_token& stop) const override;

private:
    const platform::ILoudnessReader& m_system;
};

} // namespace lmp::core::decoding
