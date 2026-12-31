#pragma once

#include <QList>
#include <QString>

#include <optional>

#include "core/catalog/CatalogModels.h"

namespace lmp::core::catalog {

// The chart of the songs played most in the genre called `genre`, among `charts`. Services
// name genres differently: "Hip-hop" is also "Hip-Hop/Rap", and "Electronic" is found in
// "Dance & electronic"; the name with the fewest other genres in it wins. Nothing for a genre
// without a chart. Pure function.
[[nodiscard]] std::optional<ChartDescriptor> genreChartFor(const QList<ChartDescriptor>& charts, const QString& genre);

} // namespace lmp::core::catalog
