#include "ui/player/PlayHistoryViewModel.h"

#include <optional>

#include "core/db/LibraryQueries.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::ui {

PlayHistoryViewModel::PlayHistoryViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_parts(parts)
{
    connect(&m_parts.player, &core::PlayerController::currentTrackChanged, this, &PlayHistoryViewModel::followPlayer);
    // Written to the library before it is announced.
    connect(&m_parts.player, &core::PlayerController::playRecorded, this, &PlayHistoryViewModel::refresh);
    connect(&m_parts.actions, &core::TrackActions::likedChanged, &m_songs, &TrackListModel::setLiked);
}

void PlayHistoryViewModel::setShown(bool shown)
{
    if (shown == m_isShown) {
        return;
    }
    m_isShown = shown;
    emit shownChanged();
    refresh();
}

void PlayHistoryViewModel::refresh()
{
    if (!m_isShown) {
        return;
    }
    core::db::TrackQuery query;
    query.filter = QStringLiteral("History");
    query.sort = QStringLiteral("Relevance");
    query.withPlays = true;
    m_songs.setTracks(m_parts.library.loadTracksForQuery(query));
    followPlayer();
}

void PlayHistoryViewModel::play(int row)
{
    if (hasRow(row)) {
        (void)m_parts.actions.play(m_songs.trackAt(row), m_songs.tracks());
    }
}

void PlayHistoryViewModel::prepareMenu(int row)
{
    if (hasRow(row)) {
        m_parts.trackMenu.prepare(m_songs.trackAt(row), m_songs.tracks());
    }
}

bool PlayHistoryViewModel::hasRow(int row) const
{
    return row >= 0 && row < m_songs.count();
}

void PlayHistoryViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    m_songs.setPlayingKey(current ? core::catalogSourceKey(*current) : QString());
}

} // namespace lmp::ui
