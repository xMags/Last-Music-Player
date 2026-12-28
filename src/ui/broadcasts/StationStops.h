#pragma once

#include "core/model/Track.h"
#include "core/stations/StationSound.h"

#include <QList>

namespace lmp::ui {

// A place on the Live radio page's dial.
struct StationStop {
    // Unknown for the popular stations, whatever they play.
    core::stations::Sound sound = core::stations::Sound::Unknown;
    QList<core::Track> stations;
    // The ones the listener saved, whatever they play.
    bool isSaved = false;

    [[nodiscard]] bool isSameAs(const StationStop& other) const
    {
        return isSaved == other.isSaved && sound == other.sound;
    }
};

// The most popular of `stations`, which come in that order, then those of each sound with
// enough of them, the sound with the most stations first.
[[nodiscard]] QList<StationStop> stationStops(const QList<core::Track>& stations);

// The same stations in nearly the same order: one that would get the same drawing as a
// station just before it moves a few places down.
[[nodiscard]] QList<core::Track> withLooksApart(QList<core::Track> stations);

// The stations that fill rows of `columns`: a last row with gaps is left out, unless it is
// the only one.
[[nodiscard]] QList<core::Track> fullRowsOf(const QList<core::Track>& stations, int columns);

} // namespace lmp::ui
