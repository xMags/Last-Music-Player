#include "ui/home/WorldPagesViewModel.h"

#include "core/catalog/ContentLanguages.h"
#include "core/library/TrackActions.h"
#include "core/melometa/HomeCountry.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/home/WorldSongs.h"
#include "ui/navigation/Navigator.h"
#include "ui/tracks/TrackMenuController.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace lmp::ui {

using core::melometa::DailyLists;
using core::melometa::HomeCountry;

namespace {

[[nodiscard]] QList<CountryCardModel::Card> cardsByName(const QList<DailyLists::Country>& countries)
{
    QList<CountryCardModel::Card> cards;
    for (const DailyLists::Country& country : countries) {
        cards.append(CountryCardModel::cardOf(country));
    }
    std::sort(cards.begin(), cards.end(), [](const CountryCardModel::Card& left, const CountryCardModel::Card& right) {
        return left.name.localeAwareCompare(right.name) < 0;
    });
    return cards;
}

} // namespace

WorldPagesViewModel::WorldPagesViewModel(const Parts& parts, QObject* parent)
    : QObject(parent)
    , m_lists(parts.lists)
    , m_actions(parts.actions)
    , m_player(parts.player)
    , m_trackMenu(parts.trackMenu)
    , m_navigator(parts.navigator)
    , m_fetchCountry(parts.fetchCountry)
    , m_servedLists(parts.servedLists)
    , m_servedWorld(parts.servedWorld)
{
    connect(&m_navigator, &Navigator::currentChanged, this, &WorldPagesViewModel::followNavigator);
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &WorldPagesViewModel::followPlayer);
    connect(&m_actions, &core::TrackActions::likedChanged, &m_topSongs, &TrackListModel::setLiked);
}

QString WorldPagesViewModel::countryName() const
{
    return m_code == HomeCountry::Worldwide ? tr("Worldwide") : core::catalog::regionDisplayName(m_code);
}

void WorldPagesViewModel::refresh()
{
    followNavigator();
}

void WorldPagesViewModel::followNavigator()
{
    ++m_request;
    const Route& route = m_navigator.current();
    if (route.kind() == Route::Kind::AroundTheWorld) {
        readCountries();
    } else if (route.kind() == Route::Kind::Country) {
        readCountry(route.param(QStringLiteral("code")));
    }
}

void WorldPagesViewModel::readCountries()
{
    if (const std::optional<DailyLists> served = m_servedLists ? m_servedLists() : std::nullopt) {
        readServedCountries(*served);
        return;
    }
    m_loading = m_countries.count() == 0;
    m_error.clear();
    emit changed();
    m_lists.load(QString()).then(this, [this, request = m_request](const Lists& lists) {
        if (request != m_request) {
            return;
        }
        if (lists) {
            showCountries(lists.value());
        }
        finishLoading(lists ? QString() : tr("The countries are not available right now."));
    });
}

void WorldPagesViewModel::readServedCountries(const DailyLists& home)
{
    const bool havePages = std::ranges::any_of(
        home.countries, [](const DailyLists::Country& country) { return country.playlistId.isEmpty(); });
    if (!havePages || m_servedWorld == nullptr) {
        showServedCountries(home.countries);
        return;
    }

    // Home has only some: the page waits for all of them rather than rearrange
    // itself.
    m_loading = m_countries.count() == 0;
    m_error.clear();
    emit changed();
    m_servedWorld->load().then(this, [this, onHome = home.countries, request = m_request](const Lists& lists) {
        if (request != m_request) {
            return;
        }
        const bool haveAll = lists && !lists.value().countries.isEmpty();
        showServedCountries(haveAll ? lists.value().countries : onHome);
    });
}

void WorldPagesViewModel::showServedCountries(const QList<DailyLists::Country>& countries)
{
    // Without the whole world: a server has no page of it.
    m_countries.setCards(cardsByName(countries));
    finishLoading(m_countries.count() > 0 ? QString() : tr("The countries are not available right now."));
}

void WorldPagesViewModel::showCountries(const DailyLists& lists)
{
    CountryCardModel::Card world{.code = HomeCountry::Worldwide, .name = tr("Worldwide"), .artists = {}};
    for (const core::catalog::CatalogItem& artist : lists.popularArtists.items.mid(0, 3)) {
        world.artists.append(artist.title);
    }
    QList<CountryCardModel::Card> cards = cardsByName(lists.countries);
    cards.prepend(std::move(world));
    m_countries.setCards(std::move(cards));
}

void WorldPagesViewModel::readCountry(const QString& code)
{
    if (code != m_code) {
        m_code = code;
        showCountry({});
    }
    m_loading = m_popularArtists.count() == 0 && m_topSongs.count() == 0;
    m_error.clear();
    emit changed();
    if (m_servedWorld != nullptr && m_servedLists && m_servedLists()) {
        loadCountry(*m_servedWorld, code, Missing::IsAnError);
        return;
    }

    const QString wanted = code == HomeCountry::Worldwide ? QString() : code;
    QFuture<void> fetched = m_fetchCountry ? m_fetchCountry(wanted) : QtFuture::makeReadyVoidFuture();
    if (fetched.isFinished()) {
        showStoredCountry(wanted, Missing::IsAnError);
        return;
    }
    // What is here already shows at once.
    showStoredCountry(wanted, Missing::IsToCome);
    fetched.then(this, [this, wanted, request = m_request]() {
        if (request == m_request) {
            showStoredCountry(wanted, Missing::IsAnError);
        }
    });
}

void WorldPagesViewModel::showStoredCountry(const QString& country, Missing missing)
{
    loadCountry(m_lists, country, missing);
}

void WorldPagesViewModel::loadCountry(core::melometa::DailyListsSource& lists, const QString& country, Missing missing)
{
    lists.load(country).then(this, [this, country, missing, request = m_request](const Lists& answer) {
        if (request != m_request) {
            return;
        }
        // A country whose file is missing is answered with the world's lists.
        const bool found = answer && answer.value().country == country;
        if (found) {
            showCountry(answer.value());
        }
        if (found || missing == Missing::IsAnError) {
            finishLoading(found ? QString() : tr("This country's music is not available right now."));
        }
    });
}

void WorldPagesViewModel::showCountry(const DailyLists& lists)
{
    m_popularArtists.setItems(lists.popularArtists.items.mid(0, CardLimit));
    m_topSongs.setTracks(m_actions.withLikes(songsOf(lists.topSongs, TopSongLimit)));
    m_newReleases.setItems(lists.newReleases.items.mid(0, CardLimit));
    m_looks.clear();
    for (const core::catalog::Shelf& shelf : {lists.popularArtists, lists.topSongs, lists.newReleases}) {
        m_looks.insert(shelf.id, {.title = shelf.title, .type = shelf.type});
    }
    followPlayer();
}

void WorldPagesViewModel::finishLoading(const QString& error)
{
    m_loading = false;
    m_error = error;
    emit changed();
}

void WorldPagesViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_player.currentTrack();
    m_topSongs.setPlayingKey(current ? core::catalogSourceKey(*current) : QString());
}

void WorldPagesViewModel::openCountry(int row)
{
    if (const std::optional<Route> route = m_countries.routeAt(row)) {
        m_navigator.push(*route);
    }
}

void WorldPagesViewModel::openCard(CatalogCardModel* cards, int row)
{
    const core::catalog::CatalogItem* item = cards != nullptr ? cards->itemAt(row) : nullptr;
    if (item == nullptr) {
        return;
    }
    if (const std::optional<Route> route = catalog_routes::routeForItem(*item)) {
        m_navigator.push(*route);
    }
}

void WorldPagesViewModel::playSong(int row)
{
    if (row >= 0 && row < m_topSongs.count()) {
        m_actions.play(m_topSongs.trackAt(row), m_topSongs.tracks());
    }
}

void WorldPagesViewModel::likeSong(int row)
{
    if (row >= 0 && row < m_topSongs.count()) {
        // The heart follows likedChanged; a refused like leaves it as it was.
        [[maybe_unused]] const std::optional<bool> liked = m_actions.toggleLike(m_topSongs.trackAt(row));
    }
}

void WorldPagesViewModel::prepareSongMenu(int row)
{
    if (row >= 0 && row < m_topSongs.count()) {
        m_trackMenu.prepare(m_topSongs.trackAt(row), m_topSongs.tracks());
    }
}

void WorldPagesViewModel::seeAllArtists()
{
    seeAll(DailyLists::PopularArtists);
}

void WorldPagesViewModel::seeAllSongs()
{
    seeAll(DailyLists::TopSongs);
}

void WorldPagesViewModel::seeAllReleases()
{
    seeAll(DailyLists::NewReleases);
}

void WorldPagesViewModel::seeAll(const QString& shelf)
{
    m_navigator.push(catalog_routes::routeForCountryShelf(shelf, m_code, m_looks.value(shelf)));
}

} // namespace lmp::ui
