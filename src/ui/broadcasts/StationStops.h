#pragma once

#include "core/model/Track.h"
#include "core/stations/StationSound.h"

#include <QList>

namespace lmp::ui {

// A place on the Live radio page's dial.
struct StationStop {
    // Unknown for the popular stations, whatever they play: all there are.
    core::stations::Sound sound = core::stations::Sound::Unknown;
    QList<core::Track> stations;
    // The ones the listener saved, whatever they play.
    bool isSaved = false;

    [[nodiscard]] bool isSameAs(const StationStop& other) const
    {
        return isSaved == other.isSaved && sound == other.sound;
    }
};

// All of `stations`, which come with the most popular first, then those of each sound with
// enough of them, the sound with the most stations first.
[[nodiscard]] QList<StationStop> stationStops(const QList<core::Track>& stations);

// The first `count` stations in nearly the same order: one that would get the same drawing
// as a station just before it moves a few places down. With a larger `count`, more follow
// the same ones.
[[nodiscard]] QList<core::Track> withLooksApart(const QList<core::Track>& stations, qsizetype count);

// The stations that fill rows of `columns`: a last row with gaps is left out, unless it is
// the only one.
[[nodiscard]] QList<core::Track> fullRowsOf(const QList<core::Track>& stations, int columns);

} // namespace lmp::ui
