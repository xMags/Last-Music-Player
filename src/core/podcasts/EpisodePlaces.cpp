#include "core/podcasts/EpisodePlaces.h"

#include "core/library/UserDataOperationGate.h"

#include <QHash>
#include <QLoggingCategory>

#include <cmath>
#include <utility>

namespace lmp::core::podcasts {

namespace {

Q_LOGGING_CATEGORY(lcPlaces, "lmp.podcasts.places")

// Moving less than this is not listening on.
constexpr double kStillSeconds = 1.0;

} // namespace

EpisodePlaces::EpisodePlaces(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
    if (!m_deps.now) {
        m_deps.now = [] { return QDateTime::currentDateTimeUtc(); };
    }
}

QList<db::HeardEpisode> EpisodePlaces::all() const
{
    return m_deps.repository.places(m_deps.account());
}

QHash<QString, EpisodePlace> EpisodePlaces::byUrl() const
{
    return m_deps.repository.placesByUrl(m_deps.account());
}

QList<Track> EpisodePlaces::started() const
{
    QList<Track> episodes;
    for (const db::HeardEpisode& heard : all()) {
        // Of one played on another device often only the place is known.
        if (isStarted(heard.place) && !heard.episode.title.isEmpty()) {
            episodes.append(heard.episode);
        }
    }
    return episodes;
}

std::optional<EpisodePlace> EpisodePlaces::placeOf(const Track& episode) const
{
    const std::optional<db::HeardEpisode> heard = m_deps.repository.placeOf(m_deps.account(), episode);
    return heard ? std::optional(heard->place) : std::nullopt;
}

double EpisodePlaces::startOf(const Track& episode) const
{
    const std::optional<EpisodePlace> place = placeOf(episode);
    return place ? startSecondsOf(*place) : 0.0;
}

void EpisodePlaces::follow(const Track& episode, double positionSeconds, double durationSeconds)
{
    if (episode.sourceUrl != m_followedUrl) {
        m_followedUrl = episode.sourceUrl;
        m_followedSeconds = startOf(episode);
    }
    if (std::abs(positionSeconds - m_followedSeconds) >= KeepEverySeconds) {
        keep(episode, positionSeconds, durationSeconds);
    }
}

void EpisodePlaces::keep(const Track& episode, double positionSeconds, double durationSeconds)
{
    if (!std::isfinite(positionSeconds) || !std::isfinite(durationSeconds) || positionSeconds < ShortestPlaceSeconds) {
        return;
    }
    const bool isSame = episode.sourceUrl == m_followedUrl;
    if (isSame && std::abs(positionSeconds - m_followedSeconds) < kStillSeconds) {
        return;
    }
    m_followedUrl = episode.sourceUrl;
    m_followedSeconds = positionSeconds;
    put(episode, {.positionSeconds = positionSeconds,
                  .durationSeconds = durationSeconds,
                  .isFinished = isFinishedAt(positionSeconds, durationSeconds)});
}

void EpisodePlaces::mark(const Track& episode, bool isPlayed)
{
    // Playing on from here is another listening.
    m_followedUrl.clear();
    const std::optional<EpisodePlace> known = placeOf(episode);
    const double length = known && known->durationSeconds > 0.0 ? known->durationSeconds : episode.durationSeconds;
    put(episode,
        {.positionSeconds = isPlayed ? length : 0.0, .durationSeconds = length, .isFinished = isPlayed});
}

void EpisodePlaces::takeIn(const QList<db::HeardEpisode>& heard)
{
    const QString account = m_deps.account();
    QHash<QString, db::HeardEpisode> known;
    for (const db::HeardEpisode& here : all()) {
        known.insert(here.episode.sourceUrl, here);
    }
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease) {
        return;
    }
    bool hasNew = false;
    for (db::HeardEpisode there : heard) {
        const auto here = known.constFind(there.episode.sourceUrl);
        const bool isKnown = here != known.cend();
        const bool isMissingDetails = isKnown && here->episode.title.isEmpty() && !there.episode.title.isEmpty();
        if (isKnown && here->place.updatedAt >= there.place.updatedAt && !isMissingDetails) {
            continue;
        }
        if (isKnown && there.episode.title.isEmpty()) {
            there.episode = here->episode;
        }
        hasNew = m_deps.repository.savePlace(account, there).isOk() || hasNew;
    }
    if (hasNew) {
        emit changed();
    }
}

void EpisodePlaces::put(const Track& episode, EpisodePlace place)
{
    const std::optional<UserDataOperationGate::Lease> lease = m_deps.gate.tryEnter();
    if (!lease || episode.sourceUrl.isEmpty()) {
        return;
    }
    place.updatedAt = m_deps.now();
    const db::HeardEpisode heard{.episode = episode, .place = place};
    const QString account = m_deps.account();
    if (const Result<void> saved = m_deps.repository.savePlace(account, heard); !saved) {
        qCWarning(lcPlaces) << "Could not keep the place in an episode:" << saved.failure().detail;
        return;
    }
    (void)m_deps.repository.forgetOldPlaces(account, MaxPlaces);
    emit changed();
    emit kept(heard);
}

} // namespace lmp::core::podcasts
