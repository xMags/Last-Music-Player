#pragma once

#include "core/catalog/BroadcastSource.h"

#include <QFuture>
#include <QObject>
#include <QString>

#include <functional>

namespace lmp::core::mode {
class ModeService;
}

namespace lmp::core::radiometa {

// The podcasts and stations of the source in use, and Radiometa's stations
// when that source has none.
//
// GUI thread only, where futures finish.
class BroadcastsWithRadiometa final : public QObject, public catalog::BroadcastSource {
    Q_OBJECT

public:
    struct Dependencies {
        // The addons, or the account's server.
        std::function<catalog::BroadcastSource&()> sourceInUse;
        // Radiometa, asked for a name or for a country.
        std::function<QFuture<Stations>(const QString& name, const QString& country)> radiometa;
        const mode::ModeService& mode;
    };

    // Everything in `dependencies` outlives this object.
    explicit BroadcastsWithRadiometa(Dependencies dependencies, QObject* parent = nullptr);

    [[nodiscard]] QFuture<PopularPodcasts> popularPodcasts(const QString& country, const QString& topic) override;
    [[nodiscard]] QFuture<Podcasts> podcastsNamed(const QString& name) override;
    [[nodiscard]] QFuture<Stations> popularStations(const QString& country) override;
    [[nodiscard]] QFuture<Stations> stationsNamed(const QString& name) override;

private:
    // `asked`: what the source in use answers.
    [[nodiscard]] QFuture<Stations> orRadiometas(QFuture<Stations> asked, const QString& name, const QString& country);
    [[nodiscard]] QFuture<Stations> askRadiometa(const QString& name, const QString& country);

    Dependencies m_deps;
};

} // namespace lmp::core::radiometa
