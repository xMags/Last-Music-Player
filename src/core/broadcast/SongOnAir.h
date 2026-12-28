#pragma once

#include <QString>

namespace lmp::core::broadcast {

// The song a station says it plays, as shown: "Artist - Song", without the web
// addresses, "Unknown" and question marks that stations put around it. Empty
// when what is left names no song, such as the station's own name, a number or
// the name of a file.
[[nodiscard]] QString songOnAir(const QString& sentTitle, const QString& stationName);

} // namespace lmp::core::broadcast
