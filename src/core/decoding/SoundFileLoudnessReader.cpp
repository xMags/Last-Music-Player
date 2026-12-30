#include "core/decoding/SoundFileLoudnessReader.h"

#include <memory>
#include <optional>
#include <utility>

#include "core/decoding/OwnFormats.h"
#include "core/decoding/SoundFile.h"
#include "core/playback/LoudnessMeter.h"

namespace lmp::core::decoding {

namespace {

constexpr double LongestSeconds = 600.0;

[[nodiscard]] Result<double> measureFile(const QString& filePath, const std::stop_token& stop)
{
    const Result<std::unique_ptr<SoundFile>> opened = SoundFile::open(filePath);
    if (!opened) {
        return opened.failure();
    }
    SoundFile& file = *opened.value();
    LoudnessMeter meter(file.sampleRateHz(), static_cast<std::size_t>(file.channels()));
    while (!stop.stop_requested() && meter.measuredSeconds() < LongestSeconds) {
        const std::optional<SoundBlock> block = file.read();
        if (!block) {
            break;
        }
        meter.add(block->samples);
    }
    if (stop.stop_requested()) {
        return Failure::of(FailureKind::Cancelled);
    }
    const std::optional<double> loudness = meter.loudness();
    if (!loudness) {
        return Failure::of(FailureKind::NotFound, QStringLiteral("the file holds no sound"));
    }
    return *loudness;
}

} // namespace

SoundFileLoudnessReader::SoundFileLoudnessReader(const platform::ILoudnessReader& system)
    : m_system(system)
{
}

Result<double> SoundFileLoudnessReader::measure(const QString& filePath, const std::stop_token& stop) const
{
    if (isOwnFormat(filePath)) {
        return measureFile(filePath, stop);
    }
    Result<double> bySystem = m_system.measure(filePath, stop);
    const bool canNotDecode = !bySystem && bySystem.failure().kind == FailureKind::Unknown;
    return canNotDecode ? measureFile(filePath, stop) : std::move(bySystem);
}

} // namespace lmp::core::decoding
