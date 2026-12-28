#pragma once

#include "core/model/Track.h"

#include <QFuture>
#include <QList>

namespace lmp::core::db {
class DatabaseReader;
} // namespace lmp::core::db

namespace lmp::ui {

// The latest first: the podcast episodes that were stopped before their end, and
// the radio stations that were played.
[[nodiscard]] QFuture<QList<core::Track>> readStartedEpisodes(core::db::DatabaseReader& reader, qsizetype limit);
[[nodiscard]] QFuture<QList<core::Track>> readPlayedStations(core::db::DatabaseReader& reader, qsizetype limit);

} // namespace lmp::ui
