#pragma once

#include "core/catalog/CatalogModels.h"
#include "core/melometa/DailyLists.h"

#include <QHash>
#include <QLatin1StringView>
#include <QList>
#include <QString>

namespace lmp::core::home {

// Before the server's id of a tile that leads to playlists, not songs: a mood
// or genre, and a decade by its first year.
inline constexpr QLatin1StringView ServedMoodPrefix{"served-mood:"};
inline constexpr QLatin1StringView ServedDecadePrefix{"served-decade:"};

// The id of the tile that `item` is: the playlist's own, or one of the above.
[[nodiscard]] QString servedTileId(const catalog::CatalogItem& item);
// Whether a tile's id is one of the above.
[[nodiscard]] bool leadsToPlaylists(const QString& tileId);

// The rows of an account server's Home, sorted by what the server says they
// are about (HomeCategories.h). A server may pass on what addons linked there
// send, so nothing in it decides how Home looks.
struct ServedHome {
    // Rows without a category: the server's own music, in its order.
    QList<catalog::Shelf> own;
    // Chosen for this listener.
    QList<catalog::Shelf> forYou;
    // What fills the app's own sections, under the app's names. Each tile goes
    // by its servedTileId.
    melometa::DailyLists lists = melometa::DailyLists::named();
    // The server's ids of those lists that have a page with all of them, by
    // the app's (DailyLists::TopSongs and so on).
    QHash<QString, QString> listIds;
    // Podcasts and live radio.
    QList<catalog::Shelf> broadcasts;
    // Rows of linked addons that fit no category of the app's.
    QList<catalog::Shelf> others;
};

// Each category is taken once, from the first row that has it. Countries with
// playlists come among the rows, those with a page of their own apart. Pure
// function.
[[nodiscard]] ServedHome sortServedShelves(const QList<catalog::Shelf>& shelves,
                                           const QList<catalog::CountryArtists>& countries = {});

} // namespace lmp::core::home
