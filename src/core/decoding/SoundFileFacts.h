#pragma once

// Internal to src/core/decoding: what an open file says about itself.

#include <QByteArray>

#include "core/decoding/SoundFile.h"
#include "core/decoding/SoundFileInput.h"

namespace lmp::core::decoding {

[[nodiscard]] SongTags tagsOf(const SoundFileInput& input);
[[nodiscard]] QByteArray coverOf(const SoundFileInput& input);
[[nodiscard]] platform::AudioFormat storedFormatOf(const SoundFileInput& input);

// Music of old consoles: a program that plays on until it is stopped.
[[nodiscard]] bool isEndless(const SoundFileInput& input);

// The sound of a DSD file: one bit at a time, millions of times a second.
[[nodiscard]] bool isDsd(AVCodecID codec);

} // namespace lmp::core::decoding
