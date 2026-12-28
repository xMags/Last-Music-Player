#include "core/home/ServedWorld.h"

#include "core/catalog/CatalogService.h"
#include "core/home/ServedHome.h"

#include <QList>

namespace lmp::core::home {

using catalog::CountryArtists;
using catalog::CountryMusic;
using melometa::DailyLists;

ServedWorld::ServedWorld(catalog::CatalogService& catalog)
    : m_catalog(catalog)
{
}

QFuture<Result<DailyLists>> ServedWorld::load()
{
    return m_catalog.countries().then([](const Result<QList<CountryArtists>>& countries) -> Result<DailyLists> {
        if (!countries) {
            return countries.failure();
        }
        return sortServedShelves({}, countries.value()).lists;
    });
}

QFuture<Result<DailyLists>> ServedWorld::load(const QString& country)
{
    if (country.isEmpty()) {
        return load();
    }
    return m_catalog.countryMusic(country).then([](const Result<CountryMusic>& music) -> Result<DailyLists> {
        if (!music) {
            return music.failure();
        }
        const QString& code = music.value().popular.code;
        DailyLists lists = DailyLists::named();
        lists.country = code;
        lists.popularArtists.country = code;
        lists.popularArtists.items = music.value().popular.artists;
        lists.topSongs.country = code;
        lists.topSongs.items = music.value().topSongs;
        return lists;
    });
}

} // namespace lmp::core::home
