#include "core/addon/AddonBroadcasts.h"

#include "core/addon/AddonAsk.h"
#include "core/addon/AddonClient.h"
#include "core/addon/AddonList.h"

namespace lmp::core::addon {

AddonBroadcasts::AddonBroadcasts(const AddonList& addons, AddonClient& client, QObject* parent)
    : QObject(parent)
    , m_addons(addons)
    , m_client(client)
{
}

QFuture<AddonBroadcasts::Podcasts> AddonBroadcasts::popularPodcasts(const QString& country)
{
    using Shows = QList<catalog::CatalogItem>;
    return askInOrder<Shows>(
        this, m_addons.connections(AddonAbility::Podcasts),
        [this, country](const AddonConnection& addon) { return m_client.podcasts(addon, country); },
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
    return askInOrder<QList<Track>>(
        this, m_addons.connections(AddonAbility::Stations),
        [this, name, country](const AddonConnection& addon) { return m_client.stations(addon, name, country); },
        [](const QList<Track>& stations) { return !stations.isEmpty(); });
}

} // namespace lmp::core::addon
