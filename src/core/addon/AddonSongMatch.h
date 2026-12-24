#pragma once

#include "core/addon/AddonContract.h"
#include "core/model/Track.h"

#include <QList>

#include <chrono>

namespace lmp::core::addon {

// How far the lengths of two copies of one recording may be apart.
inline constexpr std::chrono::seconds LengthTolerance{10};

// The songs in `offered` that are the recording `wanted` names, the closest
// titles first and otherwise in the order given. A song counts when
//   - its title holds the song's name, and its title or channel the main
//     artist's;
//   - it is the same kind of recording: a live version, cover, remix or edit
//     only when `wanted` is one;
//   - the lengths agree, when both are known. A title with words that nothing
//     explains ("Blue Sky" for "Blue") counts only when they are.
// A wrong song is worse than none, so nothing else is guessed.
[[nodiscard]] QList<AddonSong> matchingSongs(const Track& wanted, const QList<AddonSong>& offered);

} // namespace lmp::core::addon
