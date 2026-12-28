#pragma once

#include "core/model/Track.h"

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::core::radiometa {

// Whether Radiometa is the one to play a track, also while it is switched off:
// its own stations, and those of a playback addon while no other source in use
// has stations. GUI thread only.
[[nodiscard]] bool isForRadiometa(const Track& track, const mode::ModeService& mode);

} // namespace lmp::core::radiometa
