#include "ui/home/WorldHome.h"

#include "core/library/TrackActions.h"
#include "core/melometa/HomeCountry.h"
#include "ui/home/WorldSongs.h"
#include "ui/images/ArtworkList.h"

#include <QCoreApplication>

#include <utility>

namespace lmp::ui {

namespace {

using core::melometa::DailyLists;

[[nodiscard]] QString tileObjectFor(const QString& kind, const QString& title)
{
    const ArtworkList& list = ArtworkList::shared();
    if (kind == QLatin1StringView("mood")) {
        return list.moodObjectFor(title);
    }
    return kind == QLatin1StringView("decade") ? list.decadeObjectFor(title) : list.genreFor(title).object;
}

// Shelves with names of their own as tiles that open them.
[[nodiscard]] QList<CollectionCardModel::Card> tilesOf(const QList<core::catalog::Shelf>& shelves, const QString& kind)
{
    QList<CollectionCardModel::Card> tiles;
    for (const core::catalog::Shelf& shelf : shelves) {
        tiles.append({.kind = kind, .key = shelf.id, .title = shelf.title, .tileObject = tileObjectFor(kind, shelf.title)});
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
    , m_listsToCome(parts.listsToCome)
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
    const DailyLists named = DailyLists::named();
    m_newReleasesTitle = named.newReleases.title;
    m_popularArtistsTitle = named.popularArtists.title;
    m_topSongsTitle = named.topSongs.title;
    m_popularAlbumsTitle = named.popularAlbums.title;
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
    m_isReading = true;
    m_lists.load().then(this, [this, request](const core::Result<DailyLists>& lists) {
        if (request != m_request) {
            return;
        }
        m_isReading = false;
        if (lists) {
            m_country.show(lists.value().country, lists.value().countryCodes());
            show(lists.value());
        } else {
            emit changed();
        }
    });
}

bool WorldHome::isEmpty() const
{
    return m_newReleases.count() + m_popularArtists.count() + m_topSongs.count() + m_popularAlbums.count()
        + m_countries.count() + m_moods.count() + m_genres.count() + m_decades.count() == 0;
}

bool WorldHome::isLoading() const
{
    return m_active && isEmpty() && (m_isReading || (m_listsToCome && m_listsToCome()));
}

void WorldHome::showServed(const DailyLists& lists, CountryChoice choice)
{
    stopReading();
    m_showsServed = true;
    if (choice == CountryChoice::Here) {
        // They come again, for the other country, once it changes.
        const QStringList countries = lists.countryCodes();
        const QString wanted = m_wantedCountry.wanted();
        m_country.show(countries.contains(wanted) ? wanted : QString(), countries);
        m_wantedCountry.locate();
    }
    show(lists);
}

void WorldHome::forgetServed()
{
    if (m_showsServed) {
        reset();
    }
}

void WorldHome::reset()
{
    stopReading();
    m_showsServed = false;
    show(DailyLists::named());
}

void WorldHome::stopReading()
{
    m_active = false;
    m_isReading = false;
    ++m_request;
    m_similarSongs.clear();
    m_country.show({}, {});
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
    const auto add = [&sections](int count, bool isToCome, const QString& key, const QString& title,
                                 const QString& kind) {
        const bool pending = count == 0 && isToCome;
        if (count > 0 || pending) {
            sections.append({.key = key, .title = title, .tier = {}, .capability = QStringLiteral("catalogue"),
                             .kind = kind, .link = !pending, .pending = pending});
        }
    };
    const bool isToCome = isLoading();
    const QString cards = QStringLiteral("catalog");
    // Its title names the artist, once one with enough songs is found.
    add(m_becauseYouLike.count(), m_active && m_similarSongs.isLooking(), core::melometa::SimilarSongs::ShelfId,
        m_similarSongs.shelf().title, cards);
    add(m_newReleases.count(), isToCome, DailyLists::NewReleases, m_newReleasesTitle, cards);
    add(m_popularArtists.count(), isToCome, DailyLists::PopularArtists, m_popularArtistsTitle, cards);
    add(m_countries.count(), isToCome, Countries, tr("Around the world"), QStringLiteral("countries"));
    add(m_topSongs.count(), isToCome, DailyLists::TopSongs, topSongsTitle(), QStringLiteral("songList"));
    add(m_popularAlbums.count(), isToCome, DailyLists::PopularAlbums, m_popularAlbumsTitle, cards);
    // Only addons know moods, and few do.
    add(m_moods.count(), false, Moods, tr("Moods"), QStringLiteral("moods"));
    add(m_genres.count(), isToCome, Genres, tr("Genres"), QStringLiteral("genres"));
    add(m_decades.count(), isToCome, Decades, tr("Decades"), QStringLiteral("decades"));
    return sections;
}

QString WorldHome::topSongsTitle() const
{
    const bool isOfACountry = isLoading() && !m_wantedCountry.wanted().isEmpty();
    return isOfACountry ? QCoreApplication::translate("Melometa", "Top songs") : m_topSongsTitle;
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
