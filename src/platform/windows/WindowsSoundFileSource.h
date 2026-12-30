#pragma once

// Internal to the Windows audio player, like WindowsAudioPlayerNative.h.

#include "core/decoding/SoundFile.h"

#include <memory>

#pragma warning(push, 0)
#include <winrt/Windows.Media.Core.h>
#pragma warning(pop)

namespace lmp::platform::windows {

// A file the app decodes itself, as something the system's player opens. The
// player asks for the sound, and for jumps in it, on threads of its own.
[[nodiscard]] winrt::Windows::Media::Core::MediaSource makeSoundFileSource(
    std::unique_ptr<core::decoding::SoundFile> file);

} // namespace lmp::platform::windows
