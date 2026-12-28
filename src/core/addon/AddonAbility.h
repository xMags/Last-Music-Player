#pragma once

#include <QFlags>
#include <QJsonArray>
#include <QtGlobal>

namespace lmp::core::addon {

// What an addon may offer (docs/PLAYBACK_ADDONS.md).
enum class AddonAbility : quint16 {
    Search = 1 << 0,
    // Artist, album and playlist pages.
    Pages = 1 << 1,
    // Songs similar to another one.
    Radio = 1 << 2,
    HomeRows = 1 << 3,
    // Moods, genres and decades, each with its playlists.
    Moods = 1 << 4,
    // The songs behind a link.
    Import = 1 << 5,
    Lyrics = 1 << 6,
    Download = 1 << 7,
    // The parts of a video that are no music.
    Skips = 1 << 8,
    Podcasts = 1 << 9,
    Stations = 1 << 10,
    // Finds the songs that came from somewhere else.
    Match = 1 << 11,
    // Sends the sound of what it offers.
    Stream = 1 << 12,
    // Gets a song ready before it is played.
    Prepare = 1 << 13,
};
Q_DECLARE_FLAGS(AddonAbilities, AddonAbility)
Q_DECLARE_OPERATORS_FOR_FLAGS(AddonAbilities)

// An addon with both plays every song, not only its own.
inline constexpr AddonAbilities PlaysAnySong = AddonAbility::Match | AddonAbility::Stream;

// The abilities among the names a manifest lists. Unknown names are left out,
// and so is what works only together with an ability that isn't there.
[[nodiscard]] AddonAbilities abilitiesFrom(const QJsonArray& names);
// Their names, as abilitiesFrom() reads them.
[[nodiscard]] QJsonArray abilityNames(AddonAbilities abilities);
// Whether they are any use without another addon: some only add to the rest.
[[nodiscard]] bool areUseful(AddonAbilities abilities);

} // namespace lmp::core::addon
