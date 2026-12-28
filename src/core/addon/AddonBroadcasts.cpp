#include "core/addon/AddonBroadcasts.h"

#include "core/addon/AddonAsk.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"

#include <utility>

namespace lmp::core::addon {

AddonBroadcasts::AddonBroadcasts(Dependencies dependencies, QObject* parent)
    : QObject(parent)
    , m_deps(std::move(dependencies))
{
}

QFuture<AddonBroadcasts::Podcasts> AddonBroadcasts::popularPodcasts(const QString& country)
{
    using Shows = QList<catalog::CatalogItem>;
    return askInOrder<Shows>(
        this, m_deps.addons.connections(AddonAbility::Podcasts),
        [this, country](const AddonConnection& addon) { return m_deps.client.podcasts(addon, country); },
        [](const Shows& shows) { return !shows.isEmpty(); });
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
    return askInOrder<QList<Track>>(this, m_deps.addons.connections(AddonAbility::Stations), ask, hasSome)
        .then(this,
              [this, name, country, hasSome](const Stations& answer) {
                  const bool isGood = answer && hasSome(answer.value());
                  return isGood || !m_deps.builtInOn() ? QtFuture::makeReadyValueFuture(answer)
                                                       : m_deps.builtIn(name, country);
              })
        .unwrap();
}

} // namespace lmp::core::addon
