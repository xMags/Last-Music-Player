#pragma once

#include "core/model/Track.h"

#include <QFuture>
#include <QList>

namespace lmp::core::db {
class DatabaseReader;
} // namespace lmp::core::db

namespace lmp::ui {

// From the listening history, the newest first: the podcast episodes that
// were stopped before their end, and the radio stations.
[[nodiscard]] QFuture<QList<core::Track>> readStartedEpisodes(core::db::DatabaseReader& reader, qsizetype limit);
[[nodiscard]] QFuture<QList<core::Track>> readPlayedStations(core::db::DatabaseReader& reader, qsizetype limit);

} // namespace lmp::ui
