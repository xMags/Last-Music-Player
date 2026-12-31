#include "ui/tracks/TrackMenuController.h"

#include "core/addon/AddonSongIdentity.h"
#include "core/library/TrackActions.h"
#include "core/net/UserMessages.h"
#include "ui/catalog/CatalogCardModel.h"
#include "ui/toasts/ToastQueue.h"

namespace lmp::ui {

TrackMenuController::TrackMenuController(core::TrackActions& actions, ToastQueue* toasts, QObject* parent)
    : QObject(parent)
    , m_actions(actions)
    , m_toasts(toasts)
{
}

void TrackMenuController::prepare(const core::Track& track, const QList<core::Track>& context,
                                  const QString& playlistKey)
{
    show(track, context, playlistKey, abilitiesOf(track));
}

void TrackMenuController::prepareInPlaylist(const core::Track& track, const QList<core::Track>& context,
                                            const PlaylistPlace& place)
{
    TrackMenuBuilder::Abilities abilities = abilitiesOf(track);
    abilities.moveUp = place.canMoveUp;
    abilities.moveDown = place.canMoveDown;
    show(track, context, place.key, abilities);
}

void TrackMenuController::prepareOnPodcastPage(const core::Track& episode, const QList<core::Track>& context,
                                               std::optional<bool> isDescriptionOpen)
{
    TrackMenuBuilder::Abilities abilities = abilitiesOf(episode);
    abilities.album = false;
    abilities.isDescriptionOpen = isDescriptionOpen;
    show(episode, context, {}, abilities);
}

bool TrackMenuController::prepareCard(CatalogCardModel* cards, int row)
{
    const core::catalog::CatalogItem* item = cards != nullptr ? cards->itemAt(row) : nullptr;
    if (item == nullptr || !item->track) {
        return false;
    }
    prepare(*item->track, cards->tracks());
    return true;
}

void TrackMenuController::preparePlaying(const core::Track& track)
{
    TrackMenuBuilder::Abilities abilities = abilitiesOf(track);
    abilities.play = false;
    show(track, {}, {}, abilities);
}

TrackMenuBuilder::Abilities TrackMenuController::abilitiesOf(const core::Track& track) const
{
    const bool isMarkable = m_episodes.isPlayed && core::addon::isEpisode(track);
    return {.play = m_actions.canPlay(track) || m_actions.needsPlaybackSource(track),
            .keep = m_actions.canKeep(track),
            .mix = m_actions.canStartMix(track),
            .share = m_actions.canShare(track),
            .artist = m_actions.canOpenArtist(track),
            .album = m_actions.canOpenAlbum(track),
            .download = m_downloads.state ? m_downloads.state(track) : QString(),
            .isPlayed = isMarkable ? m_episodes.isPlayed(track) : std::nullopt};
}

void TrackMenuController::show(const core::Track& track, const QList<core::Track>& context, const QString& playlistKey,
                               const TrackMenuBuilder::Abilities& abilities)
{
    m_track = track;
    // The caller's copy may be older than the like, and the menu must offer
    // what a click on it does.
    m_track.liked = m_actions.likedLookup()(track);
    m_context = context;
    m_playlistKey = playlistKey;
    m_menu.setItems(TrackMenuBuilder::songMenu(m_track, abilities, playlistKey));
}

void TrackMenuController::trigger(const QString& itemId)
{
    if (itemId == TrackMenuBuilder::Play) {
        m_actions.play(m_track, m_context);
    } else if (itemId == TrackMenuBuilder::PlayNext) {
        m_actions.playNext(m_track);
    } else if (itemId == TrackMenuBuilder::Queue) {
        m_actions.addToQueue(m_track);
    } else if (itemId == TrackMenuBuilder::Like) {
        if (const std::optional<bool> liked = m_actions.toggleLike(m_track)) {
            m_track.liked = *liked;
        }
    } else if (itemId == TrackMenuBuilder::AddToPlaylist) {
        // The newest eight, with how many songs each holds.
        constexpr qsizetype MaxChoices = 8;
        m_playlistChoices.clear();
        for (const core::Track& playlist : m_actions.playlists()) {
            if (m_playlistChoices.size() == MaxChoices) {
                break;
            }
            m_playlistChoices.append(QVariantMap{{QStringLiteral("key"), playlist.sourceUrl},
                                                 {QStringLiteral("title"), playlist.title},
                                                 {QStringLiteral("count"), playlist.trackCount}});
        }
        emit playlistChoicesChanged();
        emit playlistMenuRequested();
    } else if (itemId == TrackMenuBuilder::RemoveFromPlaylist) {
        [[maybe_unused]] const core::Result<void> removed = m_actions.removeFromPlaylist(m_track, m_playlistKey);
    } else if (itemId == TrackMenuBuilder::MoveUp) {
        emit moveRequested(-1);
    } else if (itemId == TrackMenuBuilder::MoveDown) {
        emit moveRequested(1);
    } else if (itemId == TrackMenuBuilder::Description) {
        emit descriptionToggled();
    } else if (itemId == TrackMenuBuilder::Artist) {
        m_actions.openArtist(m_track);
    } else if (itemId == TrackMenuBuilder::Album) {
        m_actions.openAlbum(m_track);
    } else if (itemId == TrackMenuBuilder::Mix) {
        m_actions.startMix(m_track);
    } else if (itemId == TrackMenuBuilder::Download || itemId == TrackMenuBuilder::RemoveDownload
               || itemId == TrackMenuBuilder::RetryDownload) {
        if (m_downloads.run) {
            m_downloads.run(m_track, itemId);
        }
    } else if (itemId == TrackMenuBuilder::MarkPlayed || itemId == TrackMenuBuilder::MarkNotPlayed) {
        if (m_episodes.mark) {
            m_episodes.mark(m_track, itemId == TrackMenuBuilder::MarkPlayed);
        }
    } else if (itemId == TrackMenuBuilder::Share) {
        m_actions.share(m_track);
    }
}

void TrackMenuController::createPlaylist(const QString& name)
{
    const QString title = name.trimmed();
    if (title.isEmpty()) {
        return;
    }
    const core::Result<QString> created = m_actions.addToNewPlaylist(m_track, title);
    if (m_toasts == nullptr) {
        return;
    }
    if (!created) {
        (void)m_toasts->show(core::net::userMessageOr(created.failure(), tr("Could not create the playlist.")), true);
        return;
    }
    (void)m_toasts->show(tr("Added to new playlist \"%1\"").arg(title));
}

void TrackMenuController::addToPlaylist(const QString& playlistKey)
{
    QString title;
    for (const QVariant& choice : std::as_const(m_playlistChoices)) {
        const QVariantMap fields = choice.toMap();
        if (fields.value(QStringLiteral("key")).toString() == playlistKey) {
            title = fields.value(QStringLiteral("title")).toString();
            break;
        }
    }
    // Only a playlist the popup offered.
    if (title.isEmpty()) {
        return;
    }
    const core::Result<void> added = m_actions.addToPlaylist(m_track, playlistKey);
    if (m_toasts == nullptr) {
        return;
    }
    if (!added) {
        (void)m_toasts->show(core::net::userMessageOr(added.failure(), tr("Could not add to the playlist.")), true);
        return;
    }
    (void)m_toasts->show(tr("Added to \"%1\"").arg(title));
}

} // namespace lmp::ui
