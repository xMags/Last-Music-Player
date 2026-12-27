#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QFuture>
#include <QList>
#include <QString>

namespace lmp::core::catalog {

// Where the Podcasts and Live radio pages get what they show.
//
// GUI thread only, where futures finish.
class BroadcastSource {
public:
    using Podcasts = Result<QList<CatalogItem>>;
    using Stations = Result<QList<Track>>;

    virtual ~BroadcastSource() = default;

    // What a country listens to; the whole world's with an empty one.
    [[nodiscard]] virtual QFuture<Podcasts> popularPodcasts(const QString& country) = 0;
    [[nodiscard]] virtual QFuture<Stations> popularStations(const QString& country) = 0;
    // Stations of any country.
    [[nodiscard]] virtual QFuture<Stations> stationsNamed(const QString& name) = 0;
};

} // namespace lmp::core::catalog
