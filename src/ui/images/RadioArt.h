#pragma once

#include <QColor>
#include <QString>
#include <QStringList>

#include <optional>

#include "core/model/Track.h"
#include "core/stations/StationSound.h"

namespace lmp::ui {

// The drawn radios that stand in for a station's logo. What the station plays picks the
// radio, and its name one of a few in one of several colours, so a station looks the same
// wherever it is shown.
struct RadioLook {
    // A picture in ":/placeholderart/radios", without its ending.
    QString radio;
    // 0 for the radio's own colours, else one of those that all radios share.
    int colours = 0;

    friend bool operator==(const RadioLook&, const RadioLook&) = default;
};

// The background behind a radio.
struct RadioColours {
    QColor edge;
    QColor middle;

    friend bool operator==(const RadioColours&, const RadioColours&) = default;
};

[[nodiscard]] QStringList radioNames();
[[nodiscard]] int radioColourCount();

[[nodiscard]] RadioLook radioLookOf(const core::Track& station);
// The radio of a kind of station; of any station for Sound::Unknown.
[[nodiscard]] RadioLook radioLookOf(core::stations::Sound sound);
[[nodiscard]] RadioColours radioColoursOf(const RadioLook& look);

// "radios/jazz/2", the picture's id at the PlaceholderArtImageProvider.
[[nodiscard]] QString radioPictureId(const RadioLook& look);
// A station's artwork id: its picture's, then what tells it from other stations.
[[nodiscard]] QString stationArtworkId(const core::Track& station);
// The look that either of these ids names; nothing for any other id.
[[nodiscard]] std::optional<RadioLook> radioLookIn(const QString& id);

} // namespace lmp::ui
