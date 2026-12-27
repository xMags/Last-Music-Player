#include "core/home/ServedHome.h"

#include "core/home/HomeCategories.h"

#include <QCoreApplication>
#include <QSet>

namespace lmp::core::home {

namespace {

using catalog::CatalogItem;
using catalog::ResourceType;
using catalog::Shelf;
using melometa::DailyLists;

// The titles stay the app's.
[[nodiscard]] bool fillList(ServedHome& home, const Shelf& shelf)
{
    DailyLists& lists = home.lists;
    for (Shelf* list : {&lists.topSongs, &lists.newReleases, &lists.popularArtists, &lists.popularAlbums}) {
        // The lists' ids are the names of their categories.
        if (list->id == shelf.category && list->type == shelf.type) {
            list->items = shelf.items;
            home.listIds.insert(list->id, shelf.id);
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool fillTiles(DailyLists& lists, const Shelf& shelf)
{
    QList<Shelf>* tiles = shelf.category == categories::Moods ? &lists.moods
        : shelf.category == categories::Genres                ? &lists.genres
        : shelf.category == categories::Decades               ? &lists.decades
                                                              : nullptr;
    if (tiles == nullptr || shelf.type != ResourceType::Playlist) {
        return false;
    }
    for (const CatalogItem& item : shelf.items) {
        Shelf tile;
        tile.id = item.opensPlaylists ? ServedMoodPrefix + item.catalogId : item.catalogId;
        tile.title = item.title;
        tile.type = item.type;
        tiles->append(std::move(tile));
    }
    return true;
}

[[nodiscard]] bool fillCountries(DailyLists& lists, const Shelf& shelf)
{
    if (shelf.category != categories::Countries || shelf.type != ResourceType::Playlist) {
        return false;
    }
    for (const CatalogItem& item : shelf.items) {
        if (!item.countryCode.isEmpty()) {
            lists.countries.append({.code = item.countryCode, .artists = {}, .playlistId = item.catalogId});
        }
    }
    return !lists.countries.isEmpty();
}

[[nodiscard]] bool addBroadcasts(ServedHome& home, const Shelf& shelf)
{
    const bool isPodcasts = shelf.category == categories::Podcasts && shelf.type == ResourceType::Playlist;
    const bool isStations = shelf.category == categories::Stations && shelf.type == ResourceType::Song;
    if (!isPodcasts && !isStations) {
        return false;
    }
    Shelf named = shelf;
    named.title = isPodcasts ? QCoreApplication::translate("Melometa", "Podcasts")
                             : QCoreApplication::translate("Melometa", "Live radio");
    home.broadcasts.append(std::move(named));
    return true;
}

void appendWhileFew(QList<Shelf>& rows, const Shelf& shelf)
{
    if (rows.size() < MaxOwnRows) {
        rows.append(shelf);
    }
}

} // namespace

ServedHome sortServedShelves(const QList<Shelf>& shelves)
{
    ServedHome home;
    home.lists.topSongs.title = QCoreApplication::translate("Melometa", "Top songs");

    QSet<QString> filled;
    for (const Shelf& shelf : shelves) {
        if (shelf.category.isEmpty()) {
            home.own.append(shelf);
            continue;
        }
        if (shelf.category == categories::ForYou) {
            appendWhileFew(home.forYou, shelf);
            continue;
        }
        if (filled.contains(shelf.category)) {
            continue;
        }
        if (fillList(home, shelf) || fillTiles(home.lists, shelf) || fillCountries(home.lists, shelf)
            || addBroadcasts(home, shelf)) {
            filled.insert(shelf.category);
            continue;
        }
        appendWhileFew(home.others, shelf);
    }
    return home;
}

} // namespace lmp::core::home
