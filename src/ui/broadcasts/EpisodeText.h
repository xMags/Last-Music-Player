#pragma once

#include "core/catalog/BroadcastSource.h"

#include <QCoreApplication>
#include <QDate>
#include <QString>

namespace lmp::ui {

// What the podcast pages write beside an episode or a podcast.
class EpisodeText {
    Q_DECLARE_TR_FUNCTIONS(EpisodeText)

public:
    // "42 min", or "1 hr 10 min" from an hour on; empty for an unknown length.
    [[nodiscard]] static QString length(double seconds);
    // "23 min left"; empty for an unknown length.
    [[nodiscard]] static QString left(double seconds);
    [[nodiscard]] static QString played();
    // "28 Dec", with the year when it is another than that of `today`. `day` is written
    // as 2026-12-28; what isn't gives nothing.
    [[nodiscard]] static QString date(const QString& day, QDate today);
    // A topic by its id or its English name; one that isn't known stays as it is.
    [[nodiscard]] static QString topic(const QString& idOrName);
    // The same, by the name its source gave it when it isn't known.
    [[nodiscard]] static QString topic(const core::catalog::PodcastTopic& topic);
};

} // namespace lmp::ui
