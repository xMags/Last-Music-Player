#pragma once

#include "core/addon/AddonItems.h"
#include "core/catalog/CatalogModels.h"
#include "core/model/Track.h"

#include <QByteArray>
#include <QLatin1StringView>
#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

namespace lmp::core::addon {

// What a row is about. The app names these itself and shows each once,
// however many addons have it.
namespace categories {
inline constexpr QLatin1StringView TopSongs{"top-songs"};
inline constexpr QLatin1StringView NewReleases{"new-releases"};
inline constexpr QLatin1StringView PopularArtists{"popular-artists"};
inline constexpr QLatin1StringView PopularAlbums{"popular-albums"};
inline constexpr QLatin1StringView Countries{"countries"};
} // namespace categories

// One row of an addon's Home answer. It holds songs, cards or countries.
struct AddonRow {
    QString id;
    // One of `categories`, or empty for a row of the addon's own.
    QString category;
    QString title;
    // Whose list it is: two lowercase letters, or empty for the whole world.
    QString country;
    QList<Track> songs;
    // Albums, artists or playlists: `cardType` says which.
    catalog::ResourceType cardType = catalog::ResourceType::Unknown;
    QList<catalog::CatalogItem> cards;
    // Codes of the countries that have lists of their own.
    QStringList countries;
};

// The rows of an answer to GET /v1/home, in the addon's order: at most
// MaxRows with MaxPerRow entries each. Rows and entries that lack what they
// need, or come a second time, are left out. Nothing when it is no such
// answer.
inline constexpr qsizetype MaxRows = 20;
inline constexpr qsizetype MaxPerRow = 50;
[[nodiscard]] std::optional<QList<AddonRow>> parseHomeRows(const QByteArray& body, const AddonHost& host);

} // namespace lmp::core::addon
