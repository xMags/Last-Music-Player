#pragma once

#include <QFlags>
#include <QJsonArray>
#include <QtGlobal>

namespace lmp::core::addon {

// What an addon may offer besides playing songs (docs/PLAYBACK_ADDONS.md).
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
};
Q_DECLARE_FLAGS(AddonAbilities, AddonAbility)
Q_DECLARE_OPERATORS_FOR_FLAGS(AddonAbilities)

// The abilities among the names a manifest lists; unknown names are left out.
[[nodiscard]] AddonAbilities abilitiesFrom(const QJsonArray& names);
// Their names, as abilitiesFrom() reads them.
[[nodiscard]] QJsonArray abilityNames(AddonAbilities abilities);

} // namespace lmp::core::addon
