#pragma once

#include "core/catalog/BroadcastSource.h"

#include <QFuture>
#include <QObject>
#include <QString>

namespace lmp::core::addon {

class AddonClient;
class AddonList;

// Podcasts and live radio stations, from the addons in the user's order; the
// next one is asked when one has none.
//
// GUI thread only, where futures finish.
class AddonBroadcasts final : public QObject, public catalog::BroadcastSource {
    Q_OBJECT

public:
    // Both outlive this object.
    AddonBroadcasts(const AddonList& addons, AddonClient& client, QObject* parent = nullptr);

    [[nodiscard]] QFuture<Podcasts> popularPodcasts(const QString& country) override;
    [[nodiscard]] QFuture<Stations> popularStations(const QString& country) override;
    [[nodiscard]] QFuture<Stations> stationsNamed(const QString& name) override;

private:
    [[nodiscard]] QFuture<Stations> askForStations(const QString& name, const QString& country);

    const AddonList& m_addons;
    AddonClient& m_client;
};

} // namespace lmp::core::addon
