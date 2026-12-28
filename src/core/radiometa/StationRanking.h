#pragma once

#include "core/radiometa/StationEntry.h"

#include <QList>
#include <QString>

namespace lmp::core::radiometa {

// The broadcasters people listen to most first, and without television.
[[nodiscard]] QList<StationEntry> ranked(QList<StationEntry> entries);

// The same for a station that is listed once per sound quality.
[[nodiscard]] QString stationKey(const QString& name);

} // namespace lmp::core::radiometa
