#pragma once

#include "core/model/Track.h"

#include <QFuture>
#include <QList>

namespace lmp::core::db {
class DatabaseReader;
} // namespace lmp::core::db

namespace lmp::ui {

// The radio stations that were played, the latest first.
[[nodiscard]] QFuture<QList<core::Track>> readPlayedStations(core::db::DatabaseReader& reader, qsizetype limit);

} // namespace lmp::ui
