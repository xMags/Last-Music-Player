#pragma once

#include <QString>

#include <optional>

#include "core/account/LibraryArtistContract.h"
#include "core/catalog/CatalogModels.h"
#include "ui/navigation/Route.h"

// Which page a catalogue card opens, and how a page's route names what it
// shows. One place, so Home, Browse, search and the pages agree.
//
// Routes and their parameters:
// - CatalogDetail: "type" (album, playlist, artist), "id" (catalogue id).
// - SourceAlbum: "provider", "catalogId", "sourceUrl", "name", "artist";
//   with "finding" = "1" the album of a song still to be found, whose
//   "title", "album", "albumCatalogId" and "durationMs" describe the song.
// - Podcast: "provider", "catalogId", "sourceUrl", "name".
// - SourceArtist: "provider", "catalogId", "sourceUrl", "name", and a
//   catalogue artist id to try first in "catalogArtistId".
// - ExternalPlaylist: "id".
// - Chart: "region", "kind", "id", "type".
// - Shelf: "key" (a Home shelf key); "country" for another country's than Home's;
//   "title" and "type" (song, album, playlist, artist) where they are known.
//   Behind a tile also "tile": mood, genre or decade.
// - Country: "code".
namespace lmp::ui::catalog_routes {

// The page a card opens; nothing for a song (it plays).
[[nodiscard]] std::optional<Route> routeForItem(const core::catalog::CatalogItem& item);
// A playlist of the catalogue's, by its id there.
[[nodiscard]] Route routeForPlaylist(const QString& catalogId, const QString& title);
[[nodiscard]] Route routeForChart(const core::catalog::ChartRef& chart);
[[nodiscard]] std::optional<core::catalog::ChartRef> chartFromRoute(const Route& route);
[[nodiscard]] Route routeForAlbumIdentity(const core::account::LibraryArtistIdentity& identity, const QString& artist);
[[nodiscard]] core::account::LibraryArtistIdentity identityFromRoute(const Route& route);
// What names an album to the services that open it.
[[nodiscard]] core::account::LibraryArtistIdentity albumIdentityOf(const core::catalog::CatalogItem& album);
// A song's first artist, as the song names it.
[[nodiscard]] core::account::LibraryArtistIdentity artistIdentityOf(const core::Track& song,
                                                                    const core::catalog::SourceTags& tags);
// One of an artist's sections in full: its id (artistSectionId) and what its page is headed.
struct ArtistSectionLook {
    QString section;
    QString title;
    QString artistName;
};
[[nodiscard]] Route routeForArtistSection(const core::catalog::ArtistPageTarget& artist, const ArtistSectionLook& look);
// The page that finds a song's album first.
[[nodiscard]] Route routeFindingAlbum(const core::Track& track);
// What is known of a shelf before its list has come: its page draws itself
// for it at once. Empty and Unknown where it is not known.
struct ShelfLook {
    QString title;
    core::catalog::ResourceType type = core::catalog::ResourceType::Unknown;
    // "mood", "genre" or "decade" for the page behind a tile of that kind.
    QString tile;
};
[[nodiscard]] Route routeForShelf(const QString& key, const ShelfLook& look = {});
// One of the lists of a country, or of HomeCountry::Worldwide.
[[nodiscard]] Route routeForCountryShelf(const QString& key, const QString& country, const ShelfLook& look = {});
[[nodiscard]] Route routeForCountry(const QString& country);
// The playlists behind a tile of the account server's (CatalogItem::leadsTo).
[[nodiscard]] Route routeForServedTile(const core::catalog::CatalogItem& item);

// The remixes and uploads a search for `query` found, opened at `type`.
[[nodiscard]] Route routeForUploads(const QString& query, core::catalog::ResourceType type);

} // namespace lmp::ui::catalog_routes
