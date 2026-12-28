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
// next one is asked when one has none. For stations, Radiometa is the last.
//
// GUI thread only, where futures finish.
class AddonBroadcasts final : public QObject, public catalog::BroadcastSource {
    Q_OBJECT

public:
    struct Dependencies {
        const AddonList& addons;
        AddonClient& client;
        // Radiometa, asked for a name or for a country while `builtInOn`.
        std::function<QFuture<Stations>(const QString& name, const QString& country)> builtIn;
        std::function<bool()> builtInOn;
    };

    // Everything in `dependencies` outlives this object.
    explicit AddonBroadcasts(Dependencies dependencies, QObject* parent = nullptr);

    [[nodiscard]] QFuture<Podcasts> popularPodcasts(const QString& country) override;
    [[nodiscard]] QFuture<Stations> popularStations(const QString& country) override;
    [[nodiscard]] QFuture<Stations> stationsNamed(const QString& name) override;

private:
    [[nodiscard]] QFuture<Stations> askForStations(const QString& name, const QString& country);

    Dependencies m_deps;
};

} // namespace lmp::core::addon
