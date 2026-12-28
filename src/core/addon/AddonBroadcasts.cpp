#include "core/addon/AddonBroadcasts.h"

#include "core/addon/AddonAsk.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"

#include <utility>

namespace lmp::core::addon {

namespace {

using Shows = QList<catalog::CatalogItem>;

[[nodiscard]] bool hasShows(const Shows& shows)
{
    return !shows.isEmpty();
}

} // namespace

AddonBroadcasts::AddonBroadcasts(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

QFuture<AddonBroadcasts::PopularPodcasts> AddonBroadcasts::popularPodcasts(const QString& country, const QString&)
{
    const auto ask = [this, country](const AddonConnection& addon) { return m_deps.client.podcasts(addon, country); };
    return askInOrder<Shows>(this, m_deps.addons.connections(AddonAbility::Podcasts), ask, &hasShows)
        .then(this, [](const Podcasts& answer) -> PopularPodcasts {
            return answer ? PopularPodcasts(catalog::PodcastChart{.podcasts = answer.value()}) : answer.failure();
        });
}

QFuture<AddonBroadcasts::Podcasts> AddonBroadcasts::podcastsNamed(const QString& name)
{
    const auto ask = [this, name](const AddonConnection& addon) {
        return m_deps.client.search(addon, name, m_deps.country())
            .then([](const Result<AddonFindings>& answer) -> Podcasts {
                return answer ? Podcasts(answer.value().found.podcasts) : answer.failure();
            });
    };
    const AddonAbilities needed = AddonAbility::Podcasts | AddonAbility::Search;
    return askInOrder<Shows>(this, m_deps.addons.connections(needed), ask, &hasShows);
}

QFuture<AddonBroadcasts::Stations> AddonBroadcasts::popularStations(const QString& country)
{
    return askForStations({}, country);
}

QFuture<AddonBroadcasts::Stations> AddonBroadcasts::stationsNamed(const QString& name)
{
    return askForStations(name, {});
}

QFuture<AddonBroadcasts::Stations> AddonBroadcasts::askForStations(const QString& name, const QString& country)
{
    const auto ask = [this, name, country](const AddonConnection& addon) {
        return m_deps.client.stations(addon, name, country);
    };
    const auto hasSome = [](const QList<Track>& stations) { return !stations.isEmpty(); };
    return askInOrder<QList<Track>>(this, m_deps.addons.connections(AddonAbility::Stations), ask, hasSome);
}

} // namespace lmp::core::addon
