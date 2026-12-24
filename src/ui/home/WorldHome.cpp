#include "ui/home/WorldHome.h"

#include "core/library/TrackActions.h"
#include "core/melometa/HomeCountry.h"
#include "ui/search/CategoryColors.h"

#include <algorithm>
#include <utility>

namespace lmp::ui {

namespace {

using core::melometa::DailyLists;

[[nodiscard]] QList<core::Track> songsOf(const core::catalog::Shelf& shelf, qsizetype limit)
{
    QList<core::Track> songs;
    for (const core::catalog::CatalogItem& item : shelf.items.first(std::min(limit, shelf.items.size()))) {
        if (item.track) {
            songs.append(*item.track);
        }
    }
    return songs;
}

} // namespace

WorldHome::WorldHome(core::melometa::DailyListsStore& lists, core::melometa::HomeCountry& country,
                     core::TrackActions& actions, QObject* parent)
    : QObject(parent)
    , m_lists(lists)
    , m_wantedCountry(country)
    , m_actions(actions)
    , m_newReleases(this)
    , m_popularArtists(this)
    , m_topSongs(this)
    , m_genres(this)
    , m_country(country, this)
{
    connect(&m_wantedCountry, &core::melometa::HomeCountry::changed, this, [this]() {
        if (m_active) {
            load();
        }
    });
}

void WorldHome::load()
{
    m_active = true;
    readLists();
    m_wantedCountry.locate();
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

    QList<CollectionCardModel::Card> tiles;
    for (const core::catalog::Shelf& genre : lists.genres) {
        const QColor color = categoryColor(tiles.size());
        tiles.append({.kind = QStringLiteral("genre"),
                      .key = genre.id,
                      .title = genre.title,
                      .gradientStart = color,
                      .gradientEnd = color});
    }
    m_genres.setCards(std::move(tiles));
    m_country.show(lists.country, lists.countries);
    emit changed();
}

QList<HomeSectionListModel::Section> WorldHome::sections() const
{
    const QString catalogue = QStringLiteral("catalogue");
    QList<HomeSectionListModel::Section> sections;
    if (m_newReleases.count() > 0) {
        sections.append({.key = DailyLists::NewReleases, .title = m_newReleasesTitle, .tier = {},
                         .capability = catalogue, .kind = QStringLiteral("catalog"), .link = true});
    }
    if (m_popularArtists.count() > 0) {
        sections.append({.key = DailyLists::PopularArtists, .title = m_popularArtistsTitle, .tier = {},
                         .capability = catalogue, .kind = QStringLiteral("catalog"), .link = true});
    }
    if (m_topSongs.count() > 0) {
        sections.append({.key = DailyLists::TopSongs, .title = m_topSongsTitle, .tier = {},
                         .capability = catalogue, .kind = QStringLiteral("songList"), .link = true});
    }
    if (m_genres.count() > 0) {
        sections.append({.key = QStringLiteral("genres"), .title = tr("Genres"), .tier = {},
                         .capability = catalogue, .kind = QStringLiteral("genres")});
    }
    return sections;
}

CatalogCardModel* WorldHome::cards(const QString& key)
{
    if (key == DailyLists::NewReleases) {
        return &m_newReleases;
    }
    return key == DailyLists::PopularArtists ? &m_popularArtists : nullptr;
}

} // namespace lmp::ui
