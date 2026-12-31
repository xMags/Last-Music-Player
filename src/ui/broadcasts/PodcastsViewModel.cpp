#include "ui/broadcasts/PodcastsViewModel.h"

#include "core/catalog/ServiceBroadcasts.h"
#include "core/library/TrackActions.h"
#include "core/playback/PlayerController.h"
#include "core/podcasts/EpisodePlaces.h"
#include "core/podcasts/FollowedPodcasts.h"
#include "core/podcasts/NewEpisodes.h"
#include "ui/broadcasts/EpisodeText.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/images/ArtworkList.h"
#include "ui/navigation/Navigator.h"
#include "ui/tracks/TrackMenuController.h"

#include <QSet>

#include <algorithm>
#include <optional>
#include <ranges>
#include <utility>

namespace lmp::ui {

namespace {

// The pages that show from here.
[[nodiscard]] bool isPodcastsPage(Route::Kind kind)
{
    return kind == Route::Kind::Podcasts || kind == Route::Kind::NewEpisodes
        || kind == Route::Kind::FollowedPodcasts || kind == Route::Kind::PodcastTopics;
}

// Of those, the ones with something from the answer about popular podcasts.
[[nodiscard]] bool showsPopular(Route::Kind kind)
{
    return kind == Route::Kind::Podcasts || kind == Route::Kind::PodcastTopics;
}

// Those that fill whole rows, or all of them when they don't fill one.
[[nodiscard]] QList<core::catalog::CatalogItem> wholeRowsOf(const QList<core::catalog::CatalogItem>& podcasts,
                                                            int columns)
{
    return columns > 0 && podcasts.size() > columns ? podcasts.first(podcasts.size() - podcasts.size() % columns)
                                                    : podcasts;
}

[[nodiscard]] CollectionCardModel::Card topicTile(const core::catalog::PodcastTopic& topic)
{
    return {.kind = QStringLiteral("topic"),
            .key = topic.id,
            .title = EpisodeText::topic(topic),
            .tileObject = ArtworkList::shared().topicObjectFor(topic.id)};
}

} // namespace

bool PodcastsViewModel::isPodcastPage(Route::Kind kind)
{
    return isPodcastsPage(kind) || kind == Route::Kind::PodcastTopic || kind == Route::Kind::Podcast;
}

PodcastsViewModel::PodcastsViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_parts(std::move(parts))
    , m_leads(m_parts.places, m_parts.player)
    , m_latest(m_parts.places, m_parts.player)
    , m_allLatest(m_parts.places, m_parts.player)
{
    connect(&m_parts.navigator, &Navigator::currentChanged, this, &PodcastsViewModel::followNavigator);
    connect(&m_parts.places, &core::podcasts::EpisodePlaces::changed, this, &PodcastsViewModel::showLatest);
    connect(&m_leads, &EpisodeListModel::dataChanged, this, &PodcastsViewModel::followLeads);
    connect(&m_leads, &EpisodeListModel::countChanged, this, &PodcastsViewModel::followLeads);
    connect(&m_parts.followed, &core::podcasts::FollowedPodcasts::changed, this, [this]() {
        showFollowed();
        if (isPodcastsPage(m_parts.navigator.current().kind())) {
            askForLatest();
        }
    });
}

void PodcastsViewModel::followNavigator()
{
    if (m_parts.navigator.current().kind() == Route::Kind::Podcasts) {
        // Opened anew, it leads with what is best to hear now.
        m_leads.setEpisodes({});
    }
    refresh();
}

void PodcastsViewModel::refresh()
{
    if (!isPodcastsPage(m_parts.navigator.current().kind())) {
        return;
    }
    followSource();
    showFollowed();
    askForLatest();
    if (showsPopular(m_parts.navigator.current().kind())) {
        askForPodcasts();
    }
}

void PodcastsViewModel::followSource()
{
    const core::catalog::BroadcastSource* source = &m_parts.broadcasts();
    if (std::exchange(m_source, source) == source) {
        return;
    }
    m_leads.setEpisodes({});
    m_latest.setEpisodes({});
    m_allLatest.setEpisodes({});
    m_found.setItems({});
    m_chart = {};
    showTopics();
}

void PodcastsViewModel::setColumns(int columns)
{
    if (columns == m_columns) {
        return;
    }
    m_columns = columns;
    if (!searching()) {
        showPopular();
    }
    showFollowed();
    emit columnsChanged();
}

// ---- What to go on with, and what is new ------------------------------------

bool PodcastsViewModel::latestLoading() const
{
    return m_isAskingLatest && m_allLatest.count() == 0 && m_allFollowed.count() > 0;
}

void PodcastsViewModel::askForLatest()
{
    m_isAskingLatest = true;
    m_hasLatestFailed = false;
    showLatest();
    m_parts.newEpisodes.latest().then(
        this, [this, request = ++m_latestRequest](const core::podcasts::NewEpisodes::Episodes& answer) {
            if (request != m_latestRequest) {
                return;
            }
            m_isAskingLatest = false;
            m_hasLatestFailed = !answer && m_allLatest.count() == 0;
            if (answer) {
                m_allLatest.setEpisodes(answer.value());
            }
            showLatest();
        });
}

void PodcastsViewModel::showLatest()
{
    const QHash<QString, core::podcasts::EpisodePlace> places = m_parts.places.byUrl();
    QSet<QString> shown;
    const auto isWanted = [this, &places, &shown](const core::Track& episode) {
        return !shown.contains(episode.sourceUrl) && !places.value(episode.sourceUrl).isFinished
            && m_parts.actions.canPlay(episode);
    };
    const auto take = [&shown, &isWanted](QList<core::Track>& into, const QList<core::Track>& from, qsizetype limit) {
        for (const core::Track& episode : from) {
            if (into.size() < limit && isWanted(episode)) {
                shown.insert(episode.sourceUrl);
                into.append(episode);
            }
        }
    };

    const QList<core::Track> newOnes = m_allLatest.episodes();
    QList<core::Track> leads;
    take(leads, m_leads.episodes(), m_leadColumns);
    take(leads, m_parts.places.started(), m_leadColumns);
    take(leads, newOnes, m_leadColumns);
    m_leads.setEpisodes(leads);

    QList<core::Track> others;
    take(others, newOnes, LatestCount + 1);
    m_hasMoreLatest = others.size() > LatestCount;
    m_latest.setEpisodes(others.first(std::min(others.size(), LatestCount)));
    emit changed();
}

void PodcastsViewModel::setLeadColumns(int columns)
{
    const int leadColumns = std::clamp(columns, 1, MostLeads);
    if (leadColumns == m_leadColumns) {
        return;
    }
    m_leadColumns = leadColumns;
    showLatest();
}

bool PodcastsViewModel::leadsStarted() const
{
    const auto rows = std::views::iota(0, m_leads.count());
    return !rows.empty() && std::ranges::all_of(rows, [this](int row) { return isLeadStarted(row); });
}

bool PodcastsViewModel::isLeadStarted(int row) const
{
    return m_leads.has(row) && m_leads.data(m_leads.index(row), EpisodeListModel::StartedRole).toBool();
}

int PodcastsViewModel::nextLead() const
{
    const auto rows = std::views::iota(0, m_leads.count());
    const auto held = std::ranges::find_if(rows, [this](int row) { return m_leads.isCurrent(row); });
    return held != rows.end() ? *held : 0;
}

void PodcastsViewModel::followLeads()
{
    const auto rows = std::views::iota(0, m_leads.count());
    const bool isPlaying = std::ranges::any_of(rows, [this](int row) {
        return m_leads.data(m_leads.index(row), EpisodeListModel::PlayingRole).toBool();
    });
    if (std::exchange(m_isLeadPlaying, isPlaying) != isPlaying) {
        emit leadPlayingChanged();
    }
}

void PodcastsViewModel::showFollowed()
{
    const QList<core::catalog::CatalogItem> podcasts = m_parts.followed.podcasts();
    m_allFollowed.setItems(podcasts);
    m_followed.setItems(m_columns > 0 ? podcasts.mid(0, m_columns) : podcasts);
    emit changed();
}

// ---- The podcasts to browse -------------------------------------------------

void PodcastsViewModel::find(const QString& name)
{
    const QString typed = name.trimmed();
    if (typed == m_name) {
        return;
    }
    const bool wasSearching = searching();
    m_name = typed;
    if (!searching() && !wasSearching) {
        emit changed();
        return;
    }
    m_found.setItems({});
    if (!searching()) {
        showPopular();
    }
    askForPodcasts();
}

void PodcastsViewModel::askForPodcasts()
{
    ++m_request;
    m_isAsking = true;
    m_error.clear();
    emit changed();
    if (searching()) {
        askForNamed();
    } else {
        askForPopular();
    }
}

void PodcastsViewModel::askForPopular()
{
    using Answer = core::catalog::BroadcastSource::PopularPodcasts;
    m_parts.broadcasts()
        .popularPodcasts(m_parts.country(), {})
        .then(this, [this, request = m_request](const Answer& answer) {
            if (request != m_request) {
                return;
            }
            if (!answer) {
                showFailure(answer.failure(), tr("The podcasts could not be loaded."));
                return;
            }
            m_isAsking = false;
            m_error = tr("No podcasts here yet.");
            m_canRetry = false;
            m_chart = answer.value();
            showTopics();
            showPopular();
        });
}

void PodcastsViewModel::askForNamed()
{
    m_parts.broadcasts()
        .podcastsNamed(m_name)
        .then(this, [this, request = m_request](const core::catalog::BroadcastSource::Podcasts& answer) {
            if (request != m_request) {
                return;
            }
            if (!answer) {
                showFailure(answer.failure(), tr("The podcasts could not be searched."));
                return;
            }
            m_isAsking = false;
            m_error = tr("No podcasts found for \"%1\".").arg(m_name);
            m_canRetry = false;
            showPodcasts(answer.value());
        });
}

void PodcastsViewModel::showTopics()
{
    QList<CollectionCardModel::Card> tiles;
    for (const core::catalog::PodcastTopic& topic : std::as_const(m_chart.topics)) {
        tiles.append(topicTile(topic));
    }
    m_topics.setCards(tiles);
}

void PodcastsViewModel::showPopular()
{
    showPodcasts(wholeRowsOf(m_chart.podcasts, m_columns));
}

void PodcastsViewModel::showPodcasts(const QList<core::catalog::CatalogItem>& podcasts)
{
    const bool isArriving = m_found.count() == 0 && !podcasts.isEmpty();
    m_found.setItems(podcasts);
    emit changed();
    if (isArriving) {
        emit foundChanged();
    }
}

void PodcastsViewModel::showFailure(const core::Failure& failure, const QString& message)
{
    m_isAsking = false;
    m_error = message;
    // The account's plan leaves podcasts out: asking again changes nothing.
    m_canRetry = failure.kind != core::FailureKind::Forbidden;
    emit changed();
}

// ---- What a click does ------------------------------------------------------

void PodcastsViewModel::openLatest()
{
    m_parts.navigator.push(Route(Route::Kind::NewEpisodes));
}

void PodcastsViewModel::openFollowed()
{
    m_parts.navigator.push(Route(Route::Kind::FollowedPodcasts));
}

void PodcastsViewModel::openTopics()
{
    m_parts.navigator.push(Route(Route::Kind::PodcastTopics));
}

void PodcastsViewModel::openTopic(int row)
{
    if (row < 0 || row >= m_chart.topics.size()) {
        return;
    }
    const core::catalog::PodcastTopic& topic = m_chart.topics.at(row);
    m_parts.navigator.push(Route(Route::Kind::PodcastTopic,
                                 {{QStringLiteral("id"), topic.id}, {QStringLiteral("name"), topic.name}}));
}

void PodcastsViewModel::openPodcast(CatalogCardModel* podcasts, int row)
{
    const core::catalog::CatalogItem* podcast = podcasts != nullptr ? podcasts->itemAt(row) : nullptr;
    if (podcast == nullptr) {
        return;
    }
    if (const std::optional<Route> route = catalog_routes::routeForItem(*podcast)) {
        m_parts.navigator.push(*route);
    }
}

void PodcastsViewModel::toggleEpisode(EpisodeListModel* episodes, int row)
{
    if (episodes == nullptr || !episodes->has(row)) {
        return;
    }
    if (episodes->isCurrent(row)) {
        m_parts.player.togglePlay();
        return;
    }
    m_parts.actions.play(episodes->episodeAt(row), episodes->episodes().sliced(row));
}

void PodcastsViewModel::toggleLead()
{
    toggleEpisode(&m_leads, nextLead());
}

void PodcastsViewModel::openPodcastOf(EpisodeListModel* episodes, int row)
{
    if (episodes == nullptr || !episodes->has(row)) {
        return;
    }
    if (const auto podcast = core::catalog::podcastOf(episodes->episodeAt(row))) {
        m_parts.navigator.push(catalog_routes::routeForAlbumIdentity(*podcast, {}));
    }
}

void PodcastsViewModel::prepareEpisodeMenu(EpisodeListModel* episodes, int row)
{
    if (episodes != nullptr && episodes->has(row)) {
        m_parts.trackMenu.prepare(episodes->episodeAt(row), episodes->episodes().sliced(row));
    }
}

} // namespace lmp::ui
