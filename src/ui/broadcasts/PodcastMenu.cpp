#include "ui/broadcasts/PodcastMenu.h"

#include "core/catalog/CatalogPresentation.h"
#include "core/library/TrackActions.h"
#include "core/playback/PlayerController.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"
#include "ui/broadcasts/PodcastPlayback.h"
#include "ui/toasts/ToastQueue.h"

#include <utility>

namespace lmp::ui {

namespace {

constexpr QLatin1StringView PlayId{"play"};
constexpr QLatin1StringView FollowId{"follow"};

} // namespace

PodcastMenu::PodcastMenu(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
{
}

bool PodcastMenu::prepare(CatalogCardModel* podcasts, int row)
{
    const core::catalog::CatalogItem* podcast = podcasts != nullptr ? podcasts->itemAt(row) : nullptr;
    if (podcast == nullptr || !podcast->collectionTarget) {
        return false;
    }
    m_podcast = *podcast;
    const bool isFollowed = m_parts.followed.isFollowed(m_podcast.sourceUrl);
    m_menu.setItems({{.id = QString(PlayId), .label = tr("Play now"), .iconName = QStringLiteral("play")},
                     {.id = QString(FollowId),
                      .label = isFollowed ? tr("Unfollow") : tr("Follow"),
                      .iconName = isFollowed ? QStringLiteral("minus-circle") : QStringLiteral("plus"),
                      .separatorBefore = true}});
    return true;
}

void PodcastMenu::trigger(const QString& itemId)
{
    if (itemId == PlayId) {
        play();
    } else if (itemId == FollowId) {
        m_parts.followed.setFollowed(m_podcast, !m_parts.followed.isFollowed(m_podcast.sourceUrl));
    }
}

void PodcastMenu::play()
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    if (!current || !isOfPodcast(*current, m_podcast.sourceUrl)) {
        readAndPlay();
        return;
    }
    if (!m_parts.player.playingOrStarting()) {
        m_parts.player.togglePlay();
    }
}

void PodcastMenu::readAndPlay()
{
    const std::optional<PodcastEpisodes::Part> part = PodcastEpisodes().next();
    if (!part) {
        return;
    }
    m_parts.read(*m_podcast.collectionTarget, *part)
        .then(this, [this, podcastUrl = m_podcast.sourceUrl, request = ++m_request](
                        const core::Result<core::catalog::Detail>& answer) {
            if (request != m_request) {
                return;
            }
            if (!answer) {
                (void)m_parts.toasts.show(tr("This podcast could not be loaded."), true);
                return;
            }
            core::catalog::Detail detail = answer.value();
            if (detail.tracks.isEmpty()) {
                (void)m_parts.toasts.show(tr("This podcast has no episodes yet."));
                return;
            }
            core::catalog::applyAlbumArtworkToTracks(detail);
            playPodcast(m_parts.actions, m_parts.places, podcastUrl, detail.tracks);
        });
}

} // namespace lmp::ui
