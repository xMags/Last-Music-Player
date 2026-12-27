#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/melometa/DailyLists.h"

#include <QHash>
#include <QLatin1StringView>
#include <QList>
#include <QString>

namespace lmp::core::home {

// Before the server's id of a tile that leads to playlists, not songs.
inline constexpr QLatin1StringView ServedMoodPrefix{"served-mood:"};

// The rows of an account server's Home, sorted by what the server says they
// are about (HomeCategories.h). A server may pass on what addons linked there
// send, so nothing in it decides how Home looks.
struct ServedHome {
    // Rows without a category: the server's own music, in its order.
    QList<catalog::Shelf> own;
    // Chosen for this listener.
    QList<catalog::Shelf> forYou;
    // What fills the app's own sections, under the app's names. Each tile's id
    // is the playlist it opens, or a mood after ServedMoodPrefix.
    melometa::DailyLists lists = melometa::DailyLists::named();
    // The server's ids of those lists that have a page with all of them, by
    // the app's (DailyLists::TopSongs and so on).
    QHash<QString, QString> listIds;
    // Podcasts and live radio.
    QList<catalog::Shelf> broadcasts;
    // Rows of linked addons that fit no category of the app's.
    QList<catalog::Shelf> others;
};

// Each category is taken once, from the first row that has it. Pure function.
[[nodiscard]] ServedHome sortServedShelves(const QList<catalog::Shelf>& shelves);

} // namespace lmp::core::home
