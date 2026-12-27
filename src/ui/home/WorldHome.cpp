#include "ui/home/WorldHome.h"

#include "core/catalog/CatalogPresentation.h"
#include "core/catalog/ContentLanguages.h"
#include "core/melometa/HomeCountry.h"
#include "ui/images/ArtworkList.h"

#include <algorithm>
#include <utility>

namespace lmp::ui {

namespace {

namespace catalog = core::catalog;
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
[[nodiscard]] QList<CollectionCardModel::Card> tilesOf(const QList<catalog::Shelf>& shelves, const QString& kind)
{
    QList<CollectionCardModel::Card> tiles;
    for (const catalog::Shelf& shelf : shelves) {
        tiles.append({.kind = kind, .key = shelf.id, .title = shelf.title, .tileObject = tileObjectFor(kind, shelf.title)});
    }
    return tiles;
}

// The chart of a whole country or of the world, whose name it has.
void addWholeChart(QList<catalog::ChartDescriptor>& charts, const catalog::Shelf& list)
{
    if (list.items.isEmpty()) {
        return;
    }
    const QString place =
        list.country.isEmpty() ? WorldHome::tr("Worldwide") : catalog::regionDisplayName(list.country);
    charts.append({.ref = {.region = list.country,
                           .kind = catalog::ChartKind::Global,
                           .id = list.id,
                           .resourceType = list.type},
                   .name = place,
                   .title = list.title,
                   .subtitle = {},
                   .regionName = place});
}

[[nodiscard]] QList<catalog::ChartDescriptor> chartsOf(const DailyLists& lists)
{
    QList<catalog::ChartDescriptor> charts;
    addWholeChart(charts, lists.topSongs);
    addWholeChart(charts, lists.popularAlbums);
    for (const catalog::CatalogItem& playlist : lists.genreCharts.items) {
        charts.append({.ref = {.region = lists.genreCharts.country,
                               .kind = catalog::ChartKind::Genre,
                               .id = playlist.catalogId,
                               .resourceType = catalog::ResourceType::Song},
                       .name = playlist.title,
                       .title = playlist.title,
                       .subtitle = {},
                       .regionName = {}});
    }
    return charts;
}

// Puts a section in its place once it has something, or while it is to get
// something soon.
void addSection(QList<WorldHome::Section>& sections, WorldHome::Section section, int count, bool isToCome)
{
    section.pending = count == 0 && isToCome;
    if (count > 0 || section.pending) {
        section.link = section.link && !section.pending;
        sections.append(std::move(section));
    }
}

[[nodiscard]] WorldHome::Section sectionOf(const QString& key, const QString& title, const QString& kind)
{
    return {.key = key, .title = title, .tier = {}, .capability = QStringLiteral("catalogue"), .kind = kind, .link = true};
}

} // namespace

WorldHome::WorldHome(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_lists(parts.lists)
    , m_wantedCountry(parts.country)
    , m_similarSongs(parts.similarSongs)
    , m_listsToCome(parts.listsToCome)
    , m_addonsToCome(parts.addonsToCome)
    , m_becauseYouLike(this)
    , m_newSongs(this)
    , m_newReleases(this)
    , m_biggestHits(this)
    , m_popularArtists(this)
    , m_moods(this)
    , m_genres(this)
    , m_decades(this)
    , m_countries(this)
    , m_charts(this)
    , m_country(parts.country, this)
{
    DailyLists named = DailyLists::named();
    for (const catalog::Shelf* list : named.byCategory()) {
        m_looks.insert(list->id, {.title = list->title, .type = list->type});
    }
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
    return m_newSongs.count() + m_newReleases.count() + m_biggestHits.count() + m_popularArtists.count()
        + m_moods.count() + m_genres.count() + m_decades.count() + m_countries.count() + m_charts.count() == 0;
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
    m_newSongs.setItems(lists.newSongs.items.mid(0, CardLimit));
    m_newReleases.setItems(lists.newReleases.items.mid(0, CardLimit));
    m_biggestHits.setItems(lists.biggestHits.items.mid(0, CardLimit));
    m_popularArtists.setItems(lists.popularArtists.items.mid(0, CardLimit));

    m_moods.setCards(tilesOf(lists.moods, QStringLiteral("mood")));
    m_genres.setCards(tilesOf(lists.genres, QStringLiteral("genre")));
    m_decades.setCards(tilesOf(lists.decades, QStringLiteral("decade")));
    QList<CountryCardModel::Card> countries;
    for (const DailyLists::Country& country : lists.countries.mid(0, CountryLimit)) {
        countries.append(CountryCardModel::cardOf(country));
    }
    m_countries.setCards(std::move(countries));
    m_charts.setCharts(chartsOf(lists));
    emit changed();
}

void WorldHome::showSimilarSongs()
{
    m_becauseYouLike.setItems(m_similarSongs.shelf().items.mid(0, CardLimit));
    emit changed();
}

QList<WorldHome::Section> WorldHome::forYou() const
{
    using core::melometa::SimilarSongs;

    QList<Section> sections;
    // Its title names the artist, once one with enough songs is found.
    addSection(sections, sectionOf(SimilarSongs::ShelfId, m_similarSongs.shelf().title, QStringLiteral("catalog")),
               m_becauseYouLike.count(), m_active && m_similarSongs.isLooking());
    return sections;
}

QList<WorldHome::Section> WorldHome::newAndTrending() const
{
    QList<Section> sections;
    const auto add = [this, &sections](const QString& listId, const CatalogCardModel& cards, bool isToCome) {
        addSection(sections, sectionOf(listId, m_looks.value(listId).title, QStringLiteral("catalog")), cards.count(),
                   isToCome);
    };
    add(DailyLists::NewSongs, m_newSongs, isWaitingForAddons());
    add(DailyLists::NewReleases, m_newReleases, isLoading());
    add(DailyLists::BiggestHits, m_biggestHits, isWaitingForAddons());
    add(DailyLists::PopularArtists, m_popularArtists, isLoading());
    return sections;
}

QList<WorldHome::Section> WorldHome::explore() const
{
    QList<Section> sections;
    addSection(sections, sectionOf(Moods, tr("Moods"), QStringLiteral("moods")), m_moods.count(), isWaitingForAddons());
    addSection(sections, sectionOf(Genres, tr("Genres"), QStringLiteral("genres")), m_genres.count(), isLoading());
    addSection(sections, sectionOf(Decades, tr("Decades"), QStringLiteral("decades")), m_decades.count(), isLoading());
    addSection(sections, sectionOf(Countries, tr("Around the world"), QStringLiteral("countries")), m_countries.count(),
               isLoading());

    Section charts = sectionOf(TopCharts, m_looks.value(DailyLists::GenreCharts).title, QStringLiteral("charts"));
    charts.link = catalog::chartSectionShowsSeeAll(m_charts.count());
    addSection(sections, std::move(charts), m_charts.count(), isLoading());
    return sections;
}

bool WorldHome::isWaitingForAddons() const
{
    return isLoading() && m_addonsToCome && m_addonsToCome();
}

std::optional<WorldHome::Section> WorldHome::section(const QString& key) const
{
    for (const QList<Section>& group : {forYou(), newAndTrending(), explore()}) {
        const auto found = std::ranges::find(group, key, &Section::key);
        if (found != group.cend()) {
            return *found;
        }
    }
    return std::nullopt;
}

std::optional<catalog_routes::ShelfLook> WorldHome::lookOf(const QString& listId) const
{
    const auto found = m_looks.constFind(listId);
    return found != m_looks.cend() ? std::optional(*found) : std::nullopt;
}

CatalogCardModel* WorldHome::cards(const QString& key)
{
    if (key == core::melometa::SimilarSongs::ShelfId) {
        return &m_becauseYouLike;
    }
    if (key == DailyLists::NewSongs) {
        return &m_newSongs;
    }
    if (key == DailyLists::NewReleases) {
        return &m_newReleases;
    }
    if (key == DailyLists::BiggestHits) {
        return &m_biggestHits;
    }
    return key == DailyLists::PopularArtists ? &m_popularArtists : nullptr;
}

} // namespace lmp::ui
