#pragma once

#include "core/catalog/BroadcastSource.h"

#include <QFuture>
#include <QObject>
#include <QString>

#include <functional>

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
    struct Dependencies {
        const AddonList& addons;
        AddonClient& client;
        // Whose listeners a search is for; empty for the whole world.
        std::function<QString()> country = [] { return QString(); };
    };

    // Everything in `dependencies` outlives this object.
    explicit AddonBroadcasts(Dependencies dependencies, QObject* parent = nullptr);

    [[nodiscard]] QFuture<PopularPodcasts> popularPodcasts(const QString& country, const QString& topic) override;
    [[nodiscard]] QFuture<Podcasts> podcastsNamed(const QString& name) override;
    [[nodiscard]] QFuture<Stations> popularStations(const QString& country) override;
    [[nodiscard]] QFuture<Stations> stationsNamed(const QString& name) override;

private:
    [[nodiscard]] QFuture<Stations> askForStations(const QString& name, const QString& country);

    Dependencies m_deps;
};

} // namespace lmp::core::addon
