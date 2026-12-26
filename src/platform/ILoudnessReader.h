#pragma once

#include <QString>

#include <stop_token>

#include "core/async/Result.h"

namespace lmp::platform {

// Listens through a music file, much faster than playing it, and says how
// loud it is on the whole, in LUFS (core/playback/LoudnessMeter).
//
// Thread-safe and slow: called from a worker thread.
class ILoudnessReader {
public:
    virtual ~ILoudnessReader() = default;

    // Fails when the file cannot be decoded, holds only silence, or `stop`
    // was asked for.
    [[nodiscard]] virtual core::Result<double> measure(const QString& filePath, const std::stop_token& stop) const = 0;

protected:
    ILoudnessReader() = default;
    ILoudnessReader(const ILoudnessReader&) = default;
    ILoudnessReader& operator=(const ILoudnessReader&) = default;
};

} // namespace lmp::platform
