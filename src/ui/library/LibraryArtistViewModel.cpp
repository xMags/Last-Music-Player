#include "ui/library/LibraryArtistViewModel.h"

#include "core/db/LibraryQueries.h"
#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "core/text/StoredTexts.h"
#include "ui/toasts/ToastQueue.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::ui {

LibraryArtistViewModel::LibraryArtistViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_library(parts.library)
    , m_actions(parts.actions)
    , m_player(parts.player)
    , m_follows(parts.follows)
    , m_trackMenu(parts.trackMenu)
    , m_toasts(parts.toasts)
{
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &LibraryArtistViewModel::followPlayer);
    connect(&m_actions, &core::TrackActions::likedChanged, &m_albums, &ArtistAlbumModel::setLiked);
    connect(&m_follows, &core::ArtistFollowService::followChanged, this, &LibraryArtistViewModel::followChanged);
}

void LibraryArtistViewModel::choose(const QString& key, const QString& publicId)
{
    if (key == m_key && publicId == m_publicId) {
        return;
    }
    m_key = key;
    m_publicId = publicId;
    m_followBusy = false;
    reload();
    emit chosen();
    emit followChanged();
}

void LibraryArtistViewModel::reload()
{
    core::db::TrackQuery query;
    query.groupKind = QStringLiteral("artist");
    query.groupKey = m_key;
    m_albums.setSongs(m_key.isEmpty() ? QList<core::Track>() : m_library.loadTracksForQuery(query));

    m_songs.clear();
    for (int album = 0; album < m_albums.count(); ++album) {
        m_songs.append(m_albums.songsAt(album)->tracks());
    }
    followPlayer();
    emit changed();
}

QString LibraryArtistViewModel::name() const
{
    return core::text::shownText(m_key);
}

QString LibraryArtistViewModel::info() const
{
    if (m_songs.isEmpty()) {
        return {};
    }
    int albums = 0;
    for (int row = 0; row < m_albums.count(); ++row) {
        albums += m_albums.index(row).data(ArtistAlbumModel::AlbumKeyRole).toString().isEmpty() ? 0 : 1;
    }
    const QString songs = tr("%n song(s)", nullptr, songCount());
    return albums == 0 ? songs : tr("%n album(s)", nullptr, albums) + QStringLiteral(" · ") + songs;
}

core::FollowableArtist LibraryArtistViewModel::followable() const
{
    core::FollowableArtist artist;
    artist.publicId = m_publicId;
    artist.identity.name = m_key;
    return artist;
}

bool LibraryArtistViewModel::canFollow() const
{
    return !m_key.isEmpty() && m_follows.canFollow(followable());
}

bool LibraryArtistViewModel::followed() const
{
    return canFollow() && m_follows.isFollowed(followable());
}

void LibraryArtistViewModel::toggleFollow()
{
    if (m_followBusy || !canFollow()) {
        return;
    }
    const bool wanted = !followed();
    m_followBusy = true;
    emit followChanged();
    m_follows.setFollowed(followable(), wanted).then(this, [this, wanted](const core::Result<bool>& result) {
        m_followBusy = false;
        emit followChanged();
        if (result) {
            m_toasts.show(wanted ? tr("Artist followed") : tr("Artist unfollowed"));
        } else if (result.failure().kind != core::FailureKind::Cancelled) {
            m_toasts.show(tr("Could not update artist follow state."), true);
        }
    });
}

void LibraryArtistViewModel::play()
{
    m_actions.playList(m_songs);
}

void LibraryArtistViewModel::shuffle()
{
    m_actions.shufflePlay(m_songs);
}

core::Track LibraryArtistViewModel::songAt(int album, int row) const
{
    const TrackListModel* songs = m_albums.songsAt(album);
    return songs != nullptr ? songs->trackAt(row) : core::Track{};
}

void LibraryArtistViewModel::playSong(int album, int row)
{
    const core::Track song = songAt(album, row);
    if (!song.title.isEmpty()) {
        m_actions.play(song, m_songs);
    }
}

void LibraryArtistViewModel::likeSong(int album, int row)
{
    const core::Track song = songAt(album, row);
    if (!song.title.isEmpty()) {
        [[maybe_unused]] const std::optional<bool> liked = m_actions.toggleLike(song);
    }
}

void LibraryArtistViewModel::prepareSongMenu(int album, int row)
{
    const core::Track song = songAt(album, row);
    if (!song.title.isEmpty()) {
        m_trackMenu.prepare(song, m_songs);
    }
}

void LibraryArtistViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_player.currentTrack();
    m_albums.setPlayingKey(current ? core::catalogSourceKey(*current) : QString());
}

} // namespace lmp::ui
