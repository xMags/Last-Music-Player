#include "ui/broadcasts/PlayedBroadcasts.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/db/AccountRepository.h"
#include "core/db/Database.h"
#include "core/db/DatabaseReader.h"
#include "core/db/LibraryQueries.h"
#include "core/playback/ResumePositionPolicy.h"

namespace lmp::ui {

namespace {

[[nodiscard]] bool isStartedEpisode(const core::Track& track)
{
    return core::addon::isEpisode(track) && core::canResumeFrom(track.resumePositionSeconds, track.durationSeconds);
}

[[nodiscard]] QFuture<QList<core::Track>> readPlayed(core::db::DatabaseReader& reader,
                                                     bool (*isWanted)(const core::Track&), qsizetype limit)
{
    return reader.read<QList<core::Track>>([isWanted, limit](core::db::Database& database) {
        core::db::AccountRepository accounts(database);
        core::db::LibraryQueries library(database, &accounts);
        QList<core::Track> found;
        for (const core::Track& track : library.loadHistoryTracks()) {
            if (isWanted(track) && found.size() < limit) {
                found.append(track);
            }
        }
        return found;
    });
}

} // namespace

QFuture<QList<core::Track>> readStartedEpisodes(core::db::DatabaseReader& reader, qsizetype limit)
{
    return readPlayed(reader, &isStartedEpisode, limit);
}

QFuture<QList<core::Track>> readPlayedStations(core::db::DatabaseReader& reader, qsizetype limit)
{
    return readPlayed(reader, &core::addon::isStation, limit);
}

} // namespace lmp::ui
