#pragma once

#include "platform/AudioFormat.h"

#include <QString>

namespace lmp::core {

// How the playing audio is labelled. Lossless codecs (FLAC, ALAC, PCM and
// the like) are Lossless, and Hi-Res Lossless above CD quality: more than 16 bits per
// sample or more than 48 kHz. Everything else, and a format the player could
// not report, is Standard and gets no label.
enum class AudioQuality { Standard, Lossless, HiResLossless };

[[nodiscard]] AudioQuality audioQualityOf(const platform::AudioFormat& format) noexcept;

// "24-bit · 96 kHz · FLAC": the facts behind the label, leaving out what the
// player did not report. Empty when it reported nothing useful.
[[nodiscard]] QString audioFormatSummary(const platform::AudioFormat& format);

} // namespace lmp::core
