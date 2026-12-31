#include "ui/search/SearchSource.h"

#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"

namespace lmp::ui {

LocalSearchSource::LocalSearchSource(core::db::LibraryQueries& library, core::db::GroupQueries& groups,
                                     Playlists playlists)
    : m_library(library)
    , m_groups(groups)
    , m_playlists(playlists)
{
}

void LocalSearchSource::search(const QString& query, Done done)
{
    SearchHits hits;
    core::db::TrackQuery songs;
    songs.searchText = query;
    songs.sort = QStringLiteral("DateAdded");
    songs.includeRemote = true;
    songs.limit = SongLimit;
    hits.songs = m_library.loadTrackPage(songs).tracks;
    for (const core::Track& playlist : m_groups.loadPlaylists()) {
        if (m_playlists == Playlists::OnThisPc && playlist.origin == QLatin1StringView("account")) {
            continue;
        }
        if (playlist.title.contains(query, Qt::CaseInsensitive)) {
            hits.playlists.append(playlist);
        }
    }
    done(std::move(hits));
}

} // namespace lmp::ui
