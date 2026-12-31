#include "ui/broadcasts/PodcastViewModel.h"

#include "core/catalog/CatalogPresentation.h"
#include "core/catalog/ServiceBroadcasts.h"
#include "core/library/TrackActions.h"
#include "core/playback/PlayerController.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"
#include "ui/broadcasts/EpisodeText.h"
#include "ui/broadcasts/PodcastPlayback.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/player/CoverSource.h"
#include "ui/tracks/TrackMenuController.h"

#include <optional>
#include <utility>

namespace lmp::ui {

PodcastViewModel::PodcastViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
    , m_model(m_parts.places, m_parts.player)
{
    connect(&m_parts.navigator, &Navigator::currentChanged, this, &PodcastViewModel::followNavigator);
    connect(&m_parts.followed, &core::podcasts::FollowedPodcasts::changed, this, &PodcastViewModel::changed);
    connect(&m_parts.places, &core::podcasts::EpisodePlaces::changed, this, &PodcastViewModel::changed);
    connect(&m_parts.player, &core::PlayerController::currentTrackChanged, this, &PodcastViewModel::changed);
    connect(&m_parts.player, &core::PlayerController::stateChanged, this, &PodcastViewModel::changed);
    connect(&m_parts.player, &core::PlayerController::waitingForSoundChanged, this, &PodcastViewModel::changed);
}

// ---- Loading ----------------------------------------------------------------

void PodcastViewModel::followNavigator()
{
    if (m_parts.navigator.current().kind() == Route::Kind::Podcast) {
        load(m_parts.navigator.current());
    }
}

void PodcastViewModel::openPodcastOf(const core::Track& episode)
{
    if (const auto podcast = core::catalog::podcastOf(episode)) {
        m_parts.navigator.push(catalog_routes::routeForAlbumIdentity(*podcast, {}));
    }
}

void PodcastViewModel::load(const Route& route)
{
    m_identity = catalog_routes::identityFromRoute(route);
    m_podcast = {};
    m_podcast.title = m_identity.name;
    m_podcast.collectionTarget = m_identity;
    m_podcast.sourceUrl = m_identity.sourceUrl;
    m_list = {};
    m_model.setEpisodes({});
    m_isKnown = false;
    read();
}

void PodcastViewModel::retry()
{
    read();
}

void PodcastViewModel::loadMore()
{
    if (!m_isLoading && m_isKnown && !m_hasMoreFailed) {
        read();
    }
}

void PodcastViewModel::read()
{
    const std::optional<PodcastEpisodes::Part> part = m_list.next();
    if (!part) {
        return;
    }
    m_isLoading = true;
    m_hasMoreFailed = false;
    m_error.clear();
    emit changed();
    m_parts.read(m_identity, *part).then(this, [this, part = *part, request = ++m_request](const Answer& answer) {
        if (request == m_request) {
            take(part, answer);
        }
    });
}

void PodcastViewModel::take(const PodcastEpisodes::Part& part, const Answer& answer)
{
    m_isLoading = false;
    if (!answer) {
        m_hasMoreFailed = m_isKnown;
        m_error = m_isKnown ? QString() : tr("This podcast could not be loaded.");
        emit changed();
        return;
    }
    core::catalog::Detail detail = answer.value();
    core::catalog::applyAlbumArtworkToTracks(detail);
    takePodcast(detail.item);
    m_isKnown = true;
    m_list.add(part, detail);
    m_model.setEpisodes(m_list.episodes());
    emit changed();
}

void PodcastViewModel::takePodcast(const core::catalog::CatalogItem& podcast)
{
    m_podcast = podcast;
    if (m_podcast.title.isEmpty()) {
        m_podcast.title = m_identity.name;
    }
    // The page is this podcast's whatever its source calls it.
    m_podcast.collectionTarget = m_identity;
    m_podcast.sourceUrl = m_identity.sourceUrl;
}

void PodcastViewModel::turnOrder()
{
    if (!m_list.canTurn()) {
        return;
    }
    m_list.turn();
    m_model.setEpisodes(m_list.episodes());
    // What was on its way is of the other end.
    ++m_request;
    m_isLoading = false;
    if (m_list.episodes().isEmpty()) {
        read();
    }
    emit changed();
}

// ---- What the header says ---------------------------------------------------

QString PodcastViewModel::info() const
{
    if (!m_isKnown) {
        return {};
    }
    QStringList parts;
    if (const int total = m_list.total(); total > 0) {
        parts.append(tr("%n episode(s)", nullptr, total));
    }
    if (const QString topic = m_podcast.genreNames.value(0); !topic.isEmpty()) {
        parts.append(EpisodeText::topic(topic));
    }
    return parts.join(QStringLiteral(" · "));
}

QUrl PodcastViewModel::artworkUrl() const
{
    if (m_podcast.artworkUrl.isEmpty()) {
        return {};
    }
    core::Track cover;
    cover.artworkUrl = m_podcast.artworkUrl;
    cover.sourceKind = QStringLiteral("remote");
    return CoverSource::forTrack(cover).displayUrl();
}

bool PodcastViewModel::followed() const
{
    return m_parts.followed.isFollowed(m_podcast.sourceUrl);
}

void PodcastViewModel::toggleFollowed()
{
    m_parts.followed.setFollowed(m_podcast, !followed());
}

// ---- Playing ----------------------------------------------------------------

bool PodcastViewModel::holdsCurrent() const
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    return current && isOfPodcast(*current, m_identity.sourceUrl);
}

bool PodcastViewModel::playing() const
{
    return holdsCurrent() && m_parts.player.playingOrStarting();
}

bool PodcastViewModel::goesOn() const
{
    return !playing() && (holdsCurrent() || startedEpisodeOf(m_parts.places, m_identity.sourceUrl).has_value());
}

void PodcastViewModel::toggle()
{
    if (holdsCurrent()) {
        m_parts.player.togglePlay();
        return;
    }
    playPodcast(m_parts.actions, m_parts.places, m_identity.sourceUrl, m_list.episodes());
}

void PodcastViewModel::toggleEpisode(int row)
{
    if (!m_model.has(row)) {
        return;
    }
    if (m_model.isCurrent(row)) {
        m_parts.player.togglePlay();
        return;
    }
    m_parts.actions.play(m_model.episodeAt(row), m_list.episodes().sliced(row));
}

void PodcastViewModel::prepareEpisodeMenu(int row, bool isDescriptionOpen)
{
    if (!m_model.has(row)) {
        return;
    }
    const core::Track& episode = m_model.episodeAt(row);
    m_parts.trackMenu.prepareOnPodcastPage(episode, m_list.episodes().sliced(row),
                                           episode.notes.isEmpty() ? std::nullopt : std::optional(isDescriptionOpen));
}

void PodcastViewModel::shuffle()
{
    m_parts.actions.shufflePlay(m_list.episodes());
}

void PodcastViewModel::playNext()
{
    m_parts.actions.playAllNext(m_list.episodes());
}

void PodcastViewModel::addToQueue()
{
    m_parts.actions.addAllToQueue(m_list.episodes());
}

void PodcastViewModel::download()
{
    if (m_parts.download && !m_list.episodes().isEmpty()) {
        (void)m_parts.download(m_podcast.title, m_podcast.subtitle, m_podcast.artworkUrl, m_list.episodes());
    }
}

} // namespace lmp::ui
