#include "ui/home/WorldHome.h"

#include "core/library/TrackActions.h"
#include "core/melometa/HomeCountry.h"
#include "ui/home/WorldSongs.h"
#include "ui/search/CategoryColors.h"

#include <utility>

namespace lmp::ui {

namespace {

using core::melometa::DailyLists;

// Shelves with names of their own as tiles that open them.
[[nodiscard]] QList<CollectionCardModel::Card> tilesOf(const QList<core::catalog::Shelf>& shelves, const QString& kind)
{
    QList<CollectionCardModel::Card> tiles;
    for (const core::catalog::Shelf& shelf : shelves) {
        const QColor color = categoryColor(tiles.size());
        tiles.append({.kind = kind, .key = shelf.id, .title = shelf.title, .gradientStart = color, .gradientEnd = color});
    }
    return tiles;
}

} // namespace

WorldHome::WorldHome(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_lists(parts.lists)
    , m_wantedCountry(parts.country)
    , m_similarSongs(parts.similarSongs)
    , m_actions(parts.actions)
    , m_newReleases(this)
    , m_popularArtists(this)
    , m_topSongs(this)
    , m_becauseYouLike(this)
    , m_popularAlbums(this)
    , m_countries(this)
    , m_moods(this)
    , m_genres(this)
    , m_decades(this)
    , m_country(parts.country, this)
{
    connect(&m_wantedCountry, &core::melometa::HomeCountry::changed, this, [this]() {
        if (m_active) {
            readLists();
            m_wantedCountry.locate();
        }
    });
    connect(&m_similarSongs, &core::melometa::SimilarSongs::changed, this, &WorldHome::showSimilarSongs);
}

void WorldHome::load(const QStringList& favouriteArtists)
{
    m_active = true;
    readLists();
    m_wantedCountry.locate();
    m_similarSongs.find(favouriteArtists);
}

void WorldHome::refresh()
{
    if (m_active) {
        readLists();
    }
}

void WorldHome::readLists()
{
    const std::uint64_t request = ++m_request;
    m_lists.load().then(this, [this, request](const core::Result<DailyLists>& lists) {
        if (request == m_request && lists) {
            show(lists.value());
        }
    });
}

void WorldHome::reset()
{
    m_active = false;
    ++m_request;
    m_similarSongs.clear();
    show({});
}

void WorldHome::show(const DailyLists& lists)
{
    m_newReleasesTitle = lists.newReleases.title;
    m_popularArtistsTitle = lists.popularArtists.title;
    m_topSongsTitle = lists.topSongs.title;
    m_newReleases.setItems(lists.newReleases.items.mid(0, CardLimit));
    m_popularArtists.setItems(lists.popularArtists.items.mid(0, CardLimit));
    m_topSongs.setTracks(m_actions.withLikes(songsOf(lists.topSongs, TopSongLimit)));

    m_popularAlbumsTitle = lists.popularAlbums.title;
    m_popularAlbums.setItems(lists.popularAlbums.items.mid(0, CardLimit));

    QList<CountryCardModel::Card> countries;
    for (const DailyLists::Country& country : lists.countries.mid(0, CountryLimit)) {
        countries.append(CountryCardModel::cardOf(country));
    }
    m_countries.setCards(std::move(countries));
    m_moods.setCards(tilesOf(lists.moods, QStringLiteral("mood")));
    m_genres.setCards(tilesOf(lists.genres, QStringLiteral("genre")));
    m_decades.setCards(tilesOf(lists.decades, QStringLiteral("decade")));
    m_country.show(lists.country, lists.countryCodes());
    emit changed();
}

void WorldHome::showSimilarSongs()
{
    m_becauseYouLike.setItems(m_similarSongs.shelf().items.mid(0, CardLimit));
    emit changed();
}

QList<HomeSectionListModel::Section> WorldHome::sections() const
{
    QList<HomeSectionListModel::Section> sections;
    const auto add = [&sections](int count, const QString& key, const QString& title, const QString& kind, bool link) {
        if (count > 0) {
            sections.append({.key = key, .title = title, .tier = {}, .capability = QStringLiteral("catalogue"),
                             .kind = kind, .link = link});
        }
    };
    const QString cards = QStringLiteral("catalog");
    add(m_becauseYouLike.count(), core::melometa::SimilarSongs::ShelfId, m_similarSongs.shelf().title, cards, true);
    add(m_newReleases.count(), DailyLists::NewReleases, m_newReleasesTitle, cards, true);
    add(m_popularArtists.count(), DailyLists::PopularArtists, m_popularArtistsTitle, cards, true);
    add(m_countries.count(), Countries, tr("Around the world"), QStringLiteral("countries"), true);
    add(m_topSongs.count(), DailyLists::TopSongs, m_topSongsTitle, QStringLiteral("songList"), true);
    add(m_popularAlbums.count(), DailyLists::PopularAlbums, m_popularAlbumsTitle, cards, true);
    add(m_moods.count(), QStringLiteral("moods"), tr("Moods"), QStringLiteral("moods"), false);
    add(m_genres.count(), QStringLiteral("genres"), tr("Genres"), QStringLiteral("genres"), false);
    add(m_decades.count(), QStringLiteral("decades"), tr("Decades"), QStringLiteral("decades"), false);
    return sections;
}

CatalogCardModel* WorldHome::cards(const QString& key)
{
    if (key == core::melometa::SimilarSongs::ShelfId) {
        return &m_becauseYouLike;
    }
    if (key == DailyLists::NewReleases) {
        return &m_newReleases;
    }
    if (key == DailyLists::PopularArtists) {
        return &m_popularArtists;
    }
    return key == DailyLists::PopularAlbums ? &m_popularAlbums : nullptr;
}

} // namespace lmp::ui
