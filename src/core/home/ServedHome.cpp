#include "core/home/ServedHome.h"

#include "core/home/HomeCategories.h"

#include <QCoreApplication>
#include <QSet>

namespace lmp::core::home {

namespace {

using catalog::CatalogItem;
using catalog::PlaylistGroup;
using catalog::ResourceType;
using catalog::Shelf;
using melometa::DailyLists;

// The titles stay the app's.
[[nodiscard]] bool fillList(ServedHome& home, const Shelf& shelf)
{
    for (Shelf* list : home.lists.byCategory()) {
        if (list->id != shelf.category || list->type != shelf.type) {
            continue;
        }
        list->items = shelf.items;
        list->country = shelf.country;
        home.listIds.insert(list->id, shelf.id);
        return true;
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
        tile.id = servedTileId(item);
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

[[nodiscard]] QList<DailyLists::Country> countriesWithPages(const QList<catalog::CountryArtists>& countries)
{
    QList<DailyLists::Country> cards;
    for (const auto& [code, artists] : countries) {
        cards.append({.code = code, .artists = artists});
    }
    return cards;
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

QString servedTileId(const CatalogItem& item)
{
    switch (item.leadsTo) {
    case PlaylistGroup::Mood:
        return ServedMoodPrefix + item.catalogId;
    case PlaylistGroup::Decade:
        return ServedDecadePrefix + item.catalogId;
    case PlaylistGroup::None:
        break;
    }
    return item.catalogId;
}

bool leadsToPlaylists(const QString& tileId)
{
    return tileId.startsWith(ServedMoodPrefix) || tileId.startsWith(ServedDecadePrefix);
}

ServedHome sortServedShelves(const QList<Shelf>& shelves, const QList<catalog::CountryArtists>& countries)
{
    ServedHome home;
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
    if (home.lists.countries.isEmpty()) {
        home.lists.countries = countriesWithPages(countries);
    }
    return home;
}

} // namespace lmp::core::home
