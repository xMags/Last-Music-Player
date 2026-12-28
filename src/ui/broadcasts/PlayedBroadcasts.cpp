#include "ui/broadcasts/PlayedBroadcasts.h"

#include "core/db/AccountRepository.h"
#include "core/db/Database.h"
#include "core/db/DatabaseReader.h"
#include "core/db/LibraryQueries.h"

namespace lmp::ui {

QFuture<QList<core::Track>> readPlayedStations(core::db::DatabaseReader& reader, qsizetype limit)
{
    return reader.read<QList<core::Track>>([limit](core::db::Database& database) {
        core::db::AccountRepository accounts(database);
        core::db::LibraryQueries library(database, &accounts);
        return library.loadPlayedStations().mid(0, limit);
    });
}

} // namespace lmp::ui
