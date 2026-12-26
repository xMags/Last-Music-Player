#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QFuture>
#include <QList>
#include <QObject>
#include <QString>

namespace lmp::core::addon {

class AddonClient;
class AddonList;

// Podcasts and live radio stations, from the addons in the user's order; the
// next one is asked when one has none.
//
// GUI thread only, where futures finish.
class AddonBroadcasts final : public QObject {
    Q_OBJECT

public:
    using Podcasts = Result<QList<catalog::CatalogItem>>;
    using Stations = Result<QList<Track>>;

    // Both outlive this object.
    AddonBroadcasts(const AddonList& addons, AddonClient& client, QObject* parent = nullptr);

    // What a country listens to; the whole world's with an empty one.
    [[nodiscard]] QFuture<Podcasts> popularPodcasts(const QString& country);
    [[nodiscard]] QFuture<Stations> popularStations(const QString& country);
    // Stations of any country.
    [[nodiscard]] QFuture<Stations> stationsNamed(const QString& name);

private:
    [[nodiscard]] QFuture<Stations> askForStations(const QString& name, const QString& country);

    const AddonList& m_addons;
    AddonClient& m_client;
};

} // namespace lmp::core::addon
