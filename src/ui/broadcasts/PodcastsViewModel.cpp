#include "ui/broadcasts/PodcastsViewModel.h"

#include "core/library/TrackActions.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "ui/broadcasts/PlayedBroadcasts.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/tracks/TrackMenuController.h"

#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

namespace lmp::ui {

PodcastsViewModel::PodcastsViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
{
    connect(&m_parts.navigator, &Navigator::currentChanged, this, &PodcastsViewModel::refresh);
    connect(&m_parts.player, &core::PlayerController::currentTrackChanged, this, [this]() {
        if (!m_started.isEmpty()) {
            emit changed();
        }
    });
}

void PodcastsViewModel::refresh()
{
    if (m_parts.navigator.current().kind() != Route::Kind::Podcasts) {
        return;
    }
    readStarted();
    askForPopular();
}

void PodcastsViewModel::readStarted()
{
    readStartedEpisodes(m_parts.reader, StartedLimit).then(this, [this](const QList<core::Track>& episodes) {
        m_started = episodes;
        m_isReady = true;
        emit changed();
    });
}

void PodcastsViewModel::askForPopular()
{
    ++m_request;
    m_isAsking = true;
    m_error.clear();
    core::catalog::BroadcastSource& source = m_parts.broadcasts();
    if (std::exchange(m_source, &source) != &source) {
        m_popular.setItems({});
    }
    emit changed();
    source.popularPodcasts(m_parts.country())
        .then(this, [this, request = m_request](const core::catalog::BroadcastSource::Podcasts& answer) {
            if (request == m_request) {
                showPopular(answer);
            }
        });
}

void PodcastsViewModel::showPopular(const core::catalog::BroadcastSource::Podcasts& answer)
{
    m_isAsking = false;
    if (answer && !answer.value().isEmpty()) {
        m_popular.setItems(answer.value());
    } else if (m_popular.count() == 0) {
        m_error = tr("Podcasts are not available right now.");
    }
    emit changed();
}

QVariantList PodcastsViewModel::startedEpisodes() const
{
    QVariantList cards;
    for (const core::Track& episode : m_started) {
        cards.append(episodeCard(episode));
    }
    return cards;
}

QVariantMap PodcastsViewModel::episodeCard(const core::Track& episode) const
{
    const std::optional<core::Track>& current = m_parts.player.currentTrack();
    const QString key = core::catalogSourceKey(episode);
    const double leftSeconds = std::max(0.0, episode.durationSeconds - episode.resumePositionSeconds);
    const int leftMinutes = std::max(1, static_cast<int>(std::lround(leftSeconds / 60.0)));
    const bool hasLength = episode.durationSeconds > 0.0;
    return {{QStringLiteral("title"), episode.title},
            {QStringLiteral("podcast"), episode.artist},
            {QStringLiteral("artworkUrl"), episode.artworkUrl},
            {QStringLiteral("artworkId"), key},
            {QStringLiteral("progress"), hasLength ? episode.resumePositionSeconds / episode.durationSeconds : 0.0},
            {QStringLiteral("leftText"), hasLength ? tr("%n min left", nullptr, leftMinutes) : QString()},
            {QStringLiteral("playing"), current && core::catalogSourceKey(*current) == key}};
}

void PodcastsViewModel::playEpisode(int row)
{
    if (row >= 0 && row < m_started.size()) {
        m_parts.actions.play(m_started.at(row));
    }
}

void PodcastsViewModel::prepareEpisodeMenu(int row)
{
    if (row >= 0 && row < m_started.size()) {
        m_parts.trackMenu.prepare(m_started.at(row), {m_started.at(row)});
    }
}

void PodcastsViewModel::openPopular(int row)
{
    const core::catalog::CatalogItem* podcast = m_popular.itemAt(row);
    if (podcast == nullptr) {
        return;
    }
    if (const std::optional<Route> route = catalog_routes::routeForItem(*podcast)) {
        m_parts.navigator.push(*route);
    }
}

} // namespace lmp::ui
