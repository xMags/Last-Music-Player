#include "ui/broadcasts/StationStops.h"

#include "ui/images/RadioArt.h"

#include <algorithm>
#include <utility>

namespace lmp::ui {

namespace {

using core::stations::Sound;

constexpr qsizetype kFewestStations = 5;
constexpr qsizetype kMostSounds = 14;

// About a row: how far apart the same radio is to stand, and how far down to look for a
// station with another one.
constexpr int kRadiosApart = 6;
constexpr qsizetype kLookAhead = 12;
// The same radio in other colours counts as this much farther away.
constexpr int kOtherColours = 2;

// How well a station follows the ones shown: the places since its radio was last there.
[[nodiscard]] int distanceFrom(const QList<RadioLook>& shown, const RadioLook& look)
{
    for (int back = 1; back <= qMin(shown.size(), qsizetype{kRadiosApart}); ++back) {
        const RadioLook& before = shown.at(shown.size() - back);
        if (before.radio == look.radio) {
            return qMin(kRadiosApart, before.colours == look.colours ? back : back + kOtherColours);
        }
    }
    return kRadiosApart;
}

// The first of the next few that follows well, or the best of them.
[[nodiscard]] qsizetype nextDifferent(const QList<RadioLook>& waiting, const QList<RadioLook>& shown)
{
    qsizetype best = 0;
    int farthest = 0;
    for (qsizetype place = 0; place < qMin(waiting.size(), kLookAhead) && farthest < kRadiosApart; ++place) {
        const int distance = distanceFrom(shown, waiting.at(place));
        if (distance > farthest) {
            best = place;
            farthest = distance;
        }
    }
    return best;
}

} // namespace

QList<StationStop> stationStops(const QList<core::Track>& stations)
{
    QList<StationStop> sounds;
    for (const Sound sound : core::stations::allSounds()) {
        sounds.append({.sound = sound, .stations = {}});
    }
    for (const core::Track& station : stations) {
        const Sound sound = core::stations::soundOf(station.title, station.artist);
        const auto stop = std::ranges::find(sounds, sound, &StationStop::sound);
        if (stop != sounds.end()) {
            stop->stations.append(station);
        }
    }

    sounds.removeIf([](const StationStop& stop) { return stop.stations.size() < kFewestStations; });
    std::ranges::stable_sort(sounds, std::ranges::greater{},
                             [](const StationStop& stop) { return stop.stations.size(); });
    sounds.resize(qMin(sounds.size(), kMostSounds));
    sounds.prepend({.sound = Sound::Unknown, .stations = stations});
    return sounds;
}

QList<core::Track> withLooksApart(const QList<core::Track>& stations, qsizetype count)
{
    // Those that the last places are chosen from too.
    QList<core::Track> candidates = stations.first(qMin(stations.size(), count + kLookAhead));
    QList<RadioLook> waiting;
    for (const core::Track& station : std::as_const(candidates)) {
        waiting.append(radioLookOf(station));
    }

    QList<core::Track> ordered;
    QList<RadioLook> shown;
    while (!candidates.isEmpty() && ordered.size() < count) {
        const qsizetype next = nextDifferent(waiting, shown);
        ordered.append(candidates.takeAt(next));
        shown.append(waiting.takeAt(next));
    }
    return ordered;
}

QList<core::Track> fullRowsOf(const QList<core::Track>& stations, int columns)
{
    if (columns <= 0 || stations.size() < columns) {
        return stations;
    }
    return stations.first(stations.size() - stations.size() % columns);
}

} // namespace lmp::ui
