#pragma once

#include "core/async/Result.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QFuture>
#include <QList>
#include <QString>

namespace lmp::core::catalog {

struct PodcastTopic {
    QString id;
    QString name;

    friend bool operator==(const PodcastTopic&, const PodcastTopic&) = default;
};

struct PodcastChart {
    // What to browse by; empty from a source that has one list only.
    QList<PodcastTopic> topics;
    QList<CatalogItem> podcasts;
};

// Where the Podcasts and Live radio pages get what they show.
//
// GUI thread only, where futures finish.
class BroadcastSource {
public:
    using PopularPodcasts = Result<PodcastChart>;
    using Podcasts = Result<QList<CatalogItem>>;
    using Stations = Result<QList<Track>>;

    virtual ~BroadcastSource() = default;

    // What a country listens to; the whole world's with an empty one.
    // `topic` is the id of one of the chart's topics, or empty for all of them.
    [[nodiscard]] virtual QFuture<PopularPodcasts> popularPodcasts(const QString& country, const QString& topic) = 0;
    [[nodiscard]] virtual QFuture<Stations> popularStations(const QString& country) = 0;
    [[nodiscard]] virtual QFuture<Podcasts> podcastsNamed(const QString& name) = 0;
    // Stations of any country.
    [[nodiscard]] virtual QFuture<Stations> stationsNamed(const QString& name) = 0;
};

} // namespace lmp::core::catalog
