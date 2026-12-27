#include "ui/home/HomeViewModel.h"
#include "core/app/PerfLog.h"

#include "ui/share/ShareController.h"

#include <QColor>
#include <algorithm>
#include <chrono>

#include "core/account/AccountSessionService.h"
#include "core/account/MusicSyncService.h"
#include "core/addon/AddonHomeRows.h"
#include "core/addon/AddonSongIdentity.h"
#include "core/addon/PersonalRows.h"
#include "core/db/LibraryQueries.h"
#include "core/home/HomeLayout.h"
#include "core/mode/ModeService.h"
#include "core/library/CollectionActions.h"
#include "core/library/HomeMixService.h"
#include "core/library/LibraryScanner.h"
#include "core/library/TrackActions.h"
#include "core/melometa/DailyLists.h"
#include "core/melometa/SimilarSongs.h"
#include "core/mode/SourceMode.h"
#include "core/model/CatalogSourceKey.h"
#include "core/model/DisplayTitle.h"
#include "core/playback/PlayerController.h"
#include "core/text/StoredTexts.h"
#include "ui/library/SystemPlaylists.h"
#include "ui/catalog/CatalogRoutes.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "ui/home/AddonHome.h"
#include "ui/home/WorldHome.h"
#include "ui/player/CoverSource.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::ui {

namespace {

// A chart row offers "See all" only past this many charts (CHART_SEE_ALL_MIN).
constexpr int ChartSeeAllMin = 4;

constexpr auto kGreetingCheck = std::chrono::minutes(1);

[[nodiscard]] QString keyOf(const HomeSectionListModel::Section& section)
{
    return section.key;
}

[[nodiscard]] QString keyOf(const HomeMixListModel::Card& mix)
{
    return mix.id;
}

template <typename Item>
[[nodiscard]] QStringList keysOf(const QList<Item>& items)
{
    QStringList keys;
    for (const Item& item : items) {
        keys.append(keyOf(item));
    }
    return keys;
}

// The items the page shows already, in the order they stand in there, then
// the new ones: what comes late pushes nothing aside.
template <typename Item>
[[nodiscard]] QList<Item> withPlacesKept(QList<Item> items, const QStringList& shown)
{
    const auto placeOf = [&shown](const Item& item) {
        const qsizetype place = shown.indexOf(keyOf(item));
        return place < 0 ? shown.size() : place;
    };
    std::stable_sort(items.begin(), items.end(), [&placeOf](const Item& left, const Item& right) {
        return placeOf(left) < placeOf(right);
    });
    return items;
}

} // namespace

HomeViewModel::HomeViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_library(parts.library)
    , m_actions(parts.actions)
    , m_player(parts.player)
    , m_mixService(parts.mixes)
    , m_trackMenu(parts.trackMenu)
    , m_navigator(parts.navigator)
    , m_now(std::move(parts.now))
    , m_mode(parts.mode)
    , m_sync(parts.sync)
    , m_session(parts.session)
    , m_share(parts.share)
    , m_download(std::move(parts.download))
{
    if (parts.catalog != nullptr && m_mode != nullptr && m_sync != nullptr && m_session != nullptr) {
        m_feed = new HomeCatalogFeed(*parts.catalog, this);
        m_singleSongs = new SingleSongLookup({.catalog = *parts.catalog}, this);
        // Gone elsewhere: a single still being looked up must not play or open now.
        connect(&m_navigator, &Navigator::currentChanged, m_singleSongs, &SingleSongLookup::forget);
        connect(m_feed, &HomeCatalogFeed::shelvesChanged, this, [this]() {
            if (accountHome()) {
                followWorldSource();
            }
        });
        connect(m_feed, &HomeCatalogFeed::changed, this, [this]() {
            readSections();
            emit catalogChanged();
        });
        connect(m_mode, &core::mode::ModeService::changed, this, [this]() {
            if (!accountHome()) {
                m_feed->reset();
            }
        });
        // A new library may bring a new layout, mixes and shelves, and plays
        // made on other devices.
        connect(m_sync, &core::account::MusicSyncService::libraryChanged, this, &HomeViewModel::followHistory);
    }
    if (parts.dailyLists != nullptr && parts.homeCountry != nullptr && parts.similarSongs != nullptr
        && m_mode != nullptr) {
        m_world = new WorldHome({.lists = *parts.dailyLists,
                                 .country = *parts.homeCountry,
                                 .similarSongs = *parts.similarSongs,
                                 .actions = m_actions,
                                 .listsToCome = std::move(parts.listsToCome)},
                                this);
        connect(m_world, &WorldHome::changed, this, [this]() {
            followPlayer();
            readSections();
            emit contentChanged();
        });
        connect(m_mode, &core::mode::ModeService::changed, this, &HomeViewModel::followWorldSource);
    }
    if (parts.addonRows != nullptr && m_mode != nullptr) {
        m_addonRows = parts.addonRows;
        m_addonHome = new AddonHome([this]() { return m_addonRows->rows(); }, m_actions, ShelfLength, this);
        connect(m_addonRows, &core::addon::AddonHomeRows::changed, m_addonHome, &AddonHome::readRows);
        connect(m_addonHome, &AddonHome::changed, this, [this]() {
            // The lists hold the addons' rows of the app's own categories.
            if (m_world != nullptr) {
                m_world->refresh();
            }
            showAddonSongs();
        });
    }
    if (parts.personalRows != nullptr && m_mode != nullptr) {
        m_personalRows = parts.personalRows;
        m_personalHome =
            new AddonHome([this]() { return m_personalRows->rowsAndPlaces(); }, m_actions, ShelfLength, this);
        connect(m_personalRows, &core::addon::PersonalRows::changed, m_personalHome, &AddonHome::readRows);
        connect(m_personalHome, &AddonHome::changed, this, &HomeViewModel::showAddonSongs);
    }
    connect(&m_mixService, &core::HomeMixService::mixesChanged, this, &HomeViewModel::readMixes);
    m_refreshSoon.setSingleShot(true);
    m_refreshSoon.setInterval(0);
    connect(&m_refreshSoon, &QTimer::timeout, this, &HomeViewModel::refresh);
    if (m_mode != nullptr) {
        connect(m_mode, &core::mode::ModeService::changed, &m_refreshSoon, qOverload<>(&QTimer::start));
    }
    connect(&parts.scanner, &core::LibraryScanner::finished, &m_refreshSoon, qOverload<>(&QTimer::start));
    connect(&parts.scanner, &core::LibraryScanner::pruned, &m_refreshSoon, qOverload<>(&QTimer::start));
    connect(&parts.collections, &core::CollectionActions::playlistsChanged, this, &HomeViewModel::readQuickTiles);
    connect(&m_actions, &core::TrackActions::playlistChanged, this, &HomeViewModel::readQuickTiles);
    connect(&m_actions, &core::TrackActions::likedChanged, this, [this](const QString& sourceKey, bool liked) {
        for (TrackListModel* shelf : songShelves()) {
            shelf->setLiked(sourceKey, liked);
        }
    });
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &HomeViewModel::followPlayer);
    // Written to the library before it is announced.
    connect(&m_player, &core::PlayerController::playRecorded, this, &HomeViewModel::followHistory);
    m_greetingTimer.setInterval(kGreetingCheck);
    connect(&m_greetingTimer, &QTimer::timeout, this, &HomeViewModel::refreshGreeting);
    m_greetingTimer.start();
    refreshGreeting();
}

QString HomeViewModel::greetingTimeFor(int hour)
{
    if (hour < 4 || hour >= 22) {
        return QStringLiteral("moon");
    }
    if (hour < 12) {
        return QStringLiteral("sunrise");
    }
    return hour < 17 ? QStringLiteral("sun") : QStringLiteral("sunset");
}

void HomeViewModel::refreshGreeting()
{
    const QString time = greetingTimeFor(m_now().time().hour());
    if (time != m_greetingTime) {
        m_greetingTime = time;
        emit greetingChanged();
    }
}

QString HomeViewModel::salutation() const
{
    if (m_greetingTime == QLatin1StringView("sunrise")) {
        return tr("Good morning");
    }
    if (m_greetingTime == QLatin1StringView("sun")) {
        return tr("Good afternoon");
    }
    return m_greetingTime == QLatin1StringView("sunset") ? tr("Good evening") : tr("Good night");
}

QString HomeViewModel::heroTitle() const
{
    return m_hero ? core::displayTitle(m_hero->title) : QString();
}

QString HomeViewModel::heroArtist() const
{
    return m_hero ? core::text::shownText(m_hero->artist) : QString();
}

QUrl HomeViewModel::heroArtworkUrl() const
{
    return m_hero ? CoverSource::forLibraryTrack(*m_hero).displayUrl() : QUrl();
}

QString HomeViewModel::heroArtworkId() const
{
    return m_hero ? CoverSource::placeholderIdFor(*m_hero) : QString();
}

bool HomeViewModel::heroHasRadio() const
{
    return m_hero && m_actions.canStartMix(*m_hero);
}

void HomeViewModel::open()
{
    // Back finds the page as it was left.
    if (!m_navigator.returning()) {
        m_onlineOrder.clear();
        m_mixOrder.clear();
    }
    refresh();
}

void HomeViewModel::followListsDownload()
{
    readSections();
    emit contentChanged();
}

void HomeViewModel::refresh()
{
    core::PerfScope perf("home refreshed");
    core::db::TrackQuery probe;
    probe.limit = 1;
    m_empty = m_library.loadTrackPage(probe).totalCount == 0;

    loadHistory();
    core::db::TrackQuery liked;
    liked.filter = QStringLiteral("Liked");
    liked.sort = QStringLiteral("DateAdded");
    liked.limit = ShelfLength;
    m_liked.setTracks(m_library.loadTrackPage(liked).tracks);
    m_recentlyAdded.setTracks(m_library.loadRecentlyAddedTracks(ShelfLength));

    m_mixService.refresh();
    readMixes();
    if (accountHome()) {
        m_feed->load();
    }
    loadFromAddons();
    readQuickTiles();
    followPlayer();
    readSections();
    emit contentChanged();
}

void HomeViewModel::loadHistory()
{
    // The newest play leads; Listen Again holds the rest, so the hero song
    // is not shown twice.
    m_history = m_library.loadHistoryTracks().mid(0, ShelfLength + 1);
    m_hero = m_history.isEmpty() ? std::nullopt : std::optional<core::Track>(m_history.constFirst());
    // A shelf is reset only when its songs changed: a reset scrolls its row
    // back to the start.
    const auto keep = [](TrackListModel& shelf, QList<core::Track> tracks) {
        const QList<core::Track>& shown = shelf.tracks();
        const bool same = std::equal(shown.cbegin(), shown.cend(), tracks.cbegin(), tracks.cend(),
                                     [](const core::Track& left, const core::Track& right) {
                                         return core::catalogSourceKey(left) == core::catalogSourceKey(right);
                                     });
        if (!same) {
            shelf.setTracks(std::move(tracks));
        }
    };
    keep(m_listenAgain, m_history.mid(1, ShelfLength));
    keep(m_mostPlayed, m_library.loadMostPlayedTracks().mid(0, ShelfLength));
}

void HomeViewModel::followHistory()
{
    loadHistory();
    followPlayer();
    // The sections also depend on whether there is a hero and on the history shelves.
    readSections();
    emit contentChanged();
}

void HomeViewModel::readMixes()
{
    QList<HomeMixListModel::Card> cards;
    bool anySongs = false;
    for (const core::HomeMix& mix : m_mixService.mixes()) {
        anySongs = anySongs || !mix.tracks.isEmpty();
        cards.append({.id = mix.id,
                      .title = mix.title,
                      .badge = mix.badge,
                      .description = mix.description,
                      .colorStart = QColor::fromRgba(mix.colorStart),
                      .colorEnd = QColor::fromRgba(mix.colorEnd),
                      .empty = mix.tracks.isEmpty()});
    }
    // Mixes made for the listener lead, but come late.
    cards = withPlacesKept(std::move(cards), m_mixOrder);
    m_mixOrder = keysOf(cards);
    // No songs in any mix: the row is left out (home.ts hasMixes).
    m_mixCards.setCards(anySongs ? std::move(cards) : QList<HomeMixListModel::Card>{});
    readSections();
}

void HomeViewModel::readQuickTiles()
{
    // Shortcuts to the user's own collections (home.ts quickTiles): the
    // system playlists with songs first, then the playlists with songs,
    // cut to whole rows of three; one or two show as they are.
    QList<CollectionCardModel::Card> tiles;
    for (const SystemPlaylist& system : systemPlaylists()) {
        core::db::TrackQuery probe = system.query;
        probe.limit = 1;
        if (m_library.loadTrackPage(probe).totalCount == 0) {
            continue;
        }
        tiles.append({.kind = QStringLiteral("system"),
                      .key = system.key,
                      .title = system.title,
                      .gradientStart = system.gradientStart,
                      .gradientEnd = system.gradientEnd,
                      .iconName = system.iconName});
    }
    for (const core::Track& playlist : m_actions.playlists()) {
        if (tiles.size() >= QuickTileLimit) {
            break;
        }
        if (playlist.trackCount <= 0) {
            continue;
        }
        // One cover, not a collage: at tile size a collage's cells are too small.
        QUrl cover;
        for (const core::Track& song : m_library.loadTracksForGroup(QStringLiteral("playlist"), playlist.sourceUrl)) {
            cover = CoverSource::forLibraryTrack(song).displayUrl();
            if (!cover.isEmpty()) {
                break;
            }
        }
        tiles.append({.kind = QStringLiteral("playlist"),
                      .key = playlist.sourceUrl,
                      .title = playlist.title,
                      .artworkUrl = cover});
    }
    const qsizetype count = std::min<qsizetype>(tiles.size(), QuickTileLimit);
    const qsizetype whole = count < QuickTileColumns ? count : count - (count % QuickTileColumns);
    m_quickTiles.setCards(tiles.mid(0, whole));
}

bool HomeViewModel::accountHome() const
{
    return m_feed != nullptr && m_mode->capabilities().showCatalogueHome;
}

bool HomeViewModel::worldHome() const
{
    return m_world != nullptr && m_mode->capabilities().discoverMusic;
}

std::optional<core::melometa::DailyLists> HomeViewModel::servedLists() const
{
    return accountHome() ? std::optional(m_feed->served().lists) : std::nullopt;
}

void HomeViewModel::followWorldSource()
{
    if (m_world == nullptr) {
        return;
    }
    if (worldHome()) {
        m_world->forgetServed();
    } else if (accountHome()) {
        const bool takesCountry = m_mode->capabilities().serverTakesCountry;
        m_world->showServed(m_feed->served().lists,
                            takesCountry ? WorldHome::CountryChoice::Here : WorldHome::CountryChoice::OnServer);
    } else {
        m_world->reset();
    }
}

bool HomeViewModel::addonHome() const
{
    return m_mode != nullptr && m_mode->mode() == core::mode::SourceMode::Addons;
}

void HomeViewModel::loadFromAddons()
{
    if (m_addonRows != nullptr) {
        m_addonRows->load();
    }
    if (!addonHome()) {
        if (m_personalRows != nullptr) {
            m_personalRows->clear();
        }
        return;
    }
    const core::addon::ListenerTaste taste = readTaste();
    if (worldHome()) {
        // Only Melometa knows songs like theirs.
        m_world->load(m_mode->melometaInUse() ? taste.artists : QStringList());
    }
    if (m_personalRows != nullptr) {
        m_personalRows->load(taste);
    }
}

core::addon::ListenerTaste HomeViewModel::readTaste()
{
    core::db::TrackQuery newestLiked;
    newestLiked.filter = QStringLiteral("Liked");
    newestLiked.sort = QStringLiteral("DateAdded");
    newestLiked.limit = LikedSongsWeighed;
    const QList<core::Track> liked = core::addon::onlySongs(m_library.loadTrackPage(newestLiked).tracks);
    const QList<core::Track> played = core::addon::onlySongs(m_library.loadMostPlayedTracks());
    return {.lastPlayed = m_hero,
            .artists = core::melometa::favouriteArtists(liked, played),
            .songs = liked.isEmpty() ? played.mid(0, LikedSongsWeighed) : liked};
}

void HomeViewModel::showAddonSongs()
{
    followPlayer();
    readSections();
    emit contentChanged();
}

TrackListModel* HomeViewModel::worldSongs()
{
    return m_world != nullptr ? m_world->topSongs() : nullptr;
}

WorldCountryPicker* HomeViewModel::worldCountry()
{
    return m_world != nullptr ? m_world->country() : nullptr;
}

CollectionCardModel* HomeViewModel::worldMoods()
{
    return m_world != nullptr ? m_world->moods() : nullptr;
}

CollectionCardModel* HomeViewModel::worldGenres()
{
    return m_world != nullptr ? m_world->genres() : nullptr;
}

CollectionCardModel* HomeViewModel::worldDecades()
{
    return m_world != nullptr ? m_world->decades() : nullptr;
}

CountryCardModel* HomeViewModel::worldCountries()
{
    return m_world != nullptr ? m_world->countries() : nullptr;
}

QList<TrackListModel*> HomeViewModel::songShelves()
{
    QList<TrackListModel*> shelves{&m_listenAgain, &m_mostPlayed, &m_liked, &m_recentlyAdded};
    if (m_world != nullptr) {
        shelves.append(m_world->topSongs());
    }
    if (m_addonHome != nullptr) {
        shelves.append(m_addonHome->songShelves());
    }
    if (m_personalHome != nullptr) {
        shelves.append(m_personalHome->songShelves());
    }
    return shelves;
}

TrackListModel* HomeViewModel::addonSongs(const QString& key)
{
    for (const AddonHome* home : {m_addonHome, m_personalHome}) {
        if (TrackListModel* songs = home != nullptr ? home->songs(key) : nullptr) {
            return songs;
        }
    }
    return nullptr;
}

bool HomeViewModel::empty() const
{
    // Music from elsewhere fills Home without a library.
    const bool filled = worldHome() || (m_addonHome != nullptr && !m_addonHome->isEmpty());
    return m_empty && !(filled && m_sections.count() > 0);
}

bool HomeViewModel::worldLoading() const
{
    return m_world != nullptr && m_world->isLoading();
}

bool HomeViewModel::catalogLoading() const
{
    return m_feed != nullptr && m_feed->loading();
}

QString HomeViewModel::catalogError() const
{
    return m_feed != nullptr ? m_feed->error() : QString();
}

bool HomeViewModel::catalogSkeleton() const
{
    return accountHome() && m_feed->showSkeleton();
}

bool HomeViewModel::catalogCached() const
{
    return m_feed != nullptr && m_feed->showingCached();
}

QString HomeViewModel::regionName() const
{
    return m_feed != nullptr ? m_feed->regionName() : QString();
}

CatalogCardModel* HomeViewModel::catalogShelf(const QString& key)
{
    if (m_world != nullptr) {
        if (CatalogCardModel* cards = m_world->cards(key)) {
            return cards;
        }
    }
    for (const AddonHome* home : {m_addonHome, m_personalHome}) {
        if (CatalogCardModel* cards = home != nullptr ? home->cards(key) : nullptr) {
            return cards;
        }
    }
    return m_feed != nullptr ? m_feed->shelf(key) : nullptr;
}

ChartCardModel* HomeViewModel::chartRow(const QString& key)
{
    return m_feed != nullptr ? m_feed->charts(key) : nullptr;
}

void HomeViewModel::playCatalogCard(const QString& key, int row)
{
    CatalogCardModel* shelf = catalogShelf(key);
    const core::catalog::CatalogItem* item = shelf != nullptr ? shelf->itemAt(row) : nullptr;
    if (item == nullptr) {
        return;
    }
    // A new click replaces a single still being looked up.
    if (item->track) {
        m_singleSongs->forget();
        m_actions.play(*item->track, shelf->tracks());
        return;
    }
    if (SingleSongLookup::isCandidate(*item, false)) {
        const core::catalog::CatalogItem release = *item;
        (void)m_singleSongs->lookUp(release, [this, release](const std::optional<core::Track>& song) {
            if (song) {
                m_actions.play(*song, {*song});
                return;
            }
            openCatalogItem(release);
        });
        return;
    }
    openCatalogItem(*item);
}

void HomeViewModel::openCatalogItem(const core::catalog::CatalogItem& item)
{
    if (const std::optional<Route> route = catalog_routes::routeForItem(item)) {
        m_navigator.push(*route);
    }
}

void HomeViewModel::openChart(const QString& key, int row)
{
    ChartCardModel* charts = chartRow(key);
    const core::catalog::ChartDescriptor* chart = charts != nullptr ? charts->chartAt(row) : nullptr;
    if (chart != nullptr) {
        m_navigator.push(catalog_routes::routeForChart(chart->ref));
    }
}

void HomeViewModel::retryCatalog()
{
    if (accountHome()) {
        m_feed->load(true);
    }
}

void HomeViewModel::leave()
{
    if (m_feed != nullptr) {
        m_feed->pause();
    }
}

QList<HomeSectionListModel::Section> HomeViewModel::servedSections(const QList<core::catalog::Shelf>& shelves) const
{
    QList<HomeSectionListModel::Section> sections;
    for (const core::catalog::Shelf& shelf : shelves) {
        const QString key = HomeCatalogFeed::keyOf(shelf);
        if (m_feed->shelf(key)->count() == 0) {
            continue;
        }
        sections.append({.key = key, .title = m_feed->shelfTitle(key), .tier = {},
                         .capability = QStringLiteral("catalogue"), .kind = QStringLiteral("catalog"),
                         .link = m_feed->shelfHasSeeAll(key)});
    }
    return sections;
}

void HomeViewModel::readAccountSections()
{
    using Section = HomeSectionListModel::Section;
    const QString local = QStringLiteral("local");
    const QString catalogue = QStringLiteral("catalogue");
    const std::optional<core::account::AccountOperationContext> context = m_session->captureOperation();
    // The service's layout for this account, else the built-in one.
    const core::home::HomeLayoutView layout(
        core::home::normalizeHomeLayout(m_sync->homeLayout(context ? context->ownerId : QString())));
    static const QHash<QString, QString> tierLabels{{QStringLiteral("you"), tr("For you")},
                                                    {QStringLiteral("new"), tr("New and trending")},
                                                    {QStringLiteral("library"), tr("From your library")},
                                                    {QStringLiteral("explore"), tr("Explore")}};
    QList<Section> sections;
    if (m_hero || m_quickTiles.count() > 0) {
        sections.append({.key = QStringLiteral("hero"), .title = {}, .tier = {}, .capability = local, .kind = QStringLiteral("hero")});
    }
    const QStringList topKeys{QStringLiteral("topSongs"), QStringLiteral("topAlbums"), QStringLiteral("topPlaylists")};
    const QHash<QString, QString> topShelfIds{{QStringLiteral("topSongs"), QStringLiteral("catalog:top-songs")},
                                              {QStringLiteral("topAlbums"), QStringLiteral("catalog:top-albums")},
                                              {QStringLiteral("topPlaylists"), QStringLiteral("catalog:top-playlists")}};
    // With no mixes and nothing played, For you is a welcome card instead of
    // two empty shelves, whatever its shelves are set to.
    const bool newListener = m_mixCards.count() == 0 && !m_hero;
    for (const core::home::HomeLayoutTier& tier : layout.tiers()) {
        QString label = layout.tierTitle(tier.key, tierLabels.value(tier.key));
        const auto add = [&sections, &label](Section section) {
            section.tier = label;
            label.clear();
            sections.append(std::move(section));
        };
        const auto addAll = [&add](const QList<Section>& all) {
            for (const Section& section : all) {
                add(section);
            }
        };
        if (tier.key == QLatin1StringView("you") && newListener) {
            add({.key = QStringLiteral("welcome"), .title = {}, .tier = {}, .capability = local,
                 .kind = QStringLiteral("welcome")});
            addAll(servedSections(m_feed->served().forYou));
            continue;
        }
        QStringList tierTops;
        for (const core::home::HomeLayoutShelf& shelf : tier.shelves) {
            if (topKeys.contains(shelf.key)) {
                tierTops.append(shelf.key);
            }
        }
        for (const core::home::HomeLayoutShelf& shelf : tier.shelves) {
            const QString& key = shelf.key;
            // The catalogue's status stands where the first Top shelf does,
            // shown or hidden, so it never goes away with a hidden shelf.
            if (!tierTops.isEmpty() && key == tierTops.first()
                && (m_feed->showSkeleton() || !m_feed->error().isEmpty() || m_feed->showingCached())) {
                add({.key = QStringLiteral("catalogStatus"), .title = {}, .tier = {}, .capability = catalogue,
                     .kind = QStringLiteral("status")});
            }
            if (shelf.enabled) {
                if (key == QLatin1StringView("mixes") && m_mixCards.count() > 0) {
                    add({.key = key, .title = layout.shelfTitle(key, tr("Your mixes")), .tier = {}, .capability = local,
                         .kind = QStringLiteral("mixes"), .link = true});
                } else if (key == QLatin1StringView("listenAgain") && m_listenAgain.count() > 0) {
                    add({.key = key, .title = layout.shelfTitle(key, tr("Listen Again")), .tier = {}, .capability = local,
                         .kind = QStringLiteral("songs"), .link = true});
                } else if (key == QLatin1StringView("mostPlayed") && m_mostPlayed.count() >= MostPlayedMinimum) {
                    add({.key = key, .title = layout.shelfTitle(key, tr("Most Played")), .tier = {}, .capability = local,
                         .kind = QStringLiteral("songs"), .link = true});
                } else if (key == QLatin1StringView("liked") && m_liked.count() > 0) {
                    add({.key = key, .title = layout.shelfTitle(key, tr("Your Liked Songs")), .tier = {},
                         .capability = local, .kind = QStringLiteral("songs"), .link = true});
                } else if (key == QLatin1StringView("recentlyAdded") && m_recentlyAdded.count() > 0) {
                    add({.key = key, .title = layout.shelfTitle(key, tr("Recently Added")), .tier = {},
                         .capability = local, .kind = QStringLiteral("songs"), .link = true});
                } else if (topShelfIds.contains(key)) {
                    const QString id = topShelfIds.value(key);
                    if (m_feed->shelf(id)->count() > 0) {
                        add({.key = id, .title = layout.shelfTitleOverride(key).value_or(m_feed->shelfTitle(id)),
                             .tier = {}, .capability = catalogue, .kind = QStringLiteral("catalog"),
                             .link = m_feed->shelfHasSeeAll(id)});
                    }
                } else if (key == QLatin1StringView("genreCharts") || key == QLatin1StringView("cityCharts")) {
                    if (m_feed->charts(key)->count() > 0) {
                        add({.key = key, .title = layout.shelfTitleOverride(key).value_or(m_feed->chartsTitle(key)),
                             .tier = {}, .capability = catalogue, .kind = QStringLiteral("charts"),
                             // CHART_SEE_ALL_MIN: "See all" once a row holds more than 4.
                             .link = m_feed->charts(key)->count() > ChartSeeAllMin});
                    }
                } else if (m_feed->shelf(key)->count() > 0) {
                    // newSongs, newAlbums, biggestHits, popularArtists, moods.
                    add({.key = key, .title = layout.shelfTitle(key, m_feed->shelfTitle(key)), .tier = {},
                         .capability = catalogue, .kind = QStringLiteral("catalog"), .link = true});
                }
            }
            // What else the service sends follows the last Top shelf: its own
            // shelves, then the app's sections, then what it passes on.
            if (!tierTops.isEmpty() && key == tierTops.last()) {
                QList<Section> own = servedSections(m_feed->served().own);
                own.removeIf([&topShelfIds](const Section& shelf) { return topShelfIds.values().contains(shelf.key); });
                addAll(own);
                addAll(m_world != nullptr ? m_world->sections() : QList<Section>());
                addAll(servedSections(m_feed->served().broadcasts));
                addAll(servedSections(m_feed->served().others));
            }
        }
        if (tier.key == QLatin1StringView("you")) {
            addAll(servedSections(m_feed->served().forYou));
        }
    }
    m_sections.setSections(std::move(sections));
}

void HomeViewModel::readSections()
{
    using Section = HomeSectionListModel::Section;
    if (accountHome()) {
        readAccountSections();
        return;
    }
    QList<Section> sections;
    const QString local = QStringLiteral("local");
    const QList<Section> online = onlineSections();
    if (m_empty) {
        m_sections.setSections(online);
        return;
    }
    if (m_hero || m_quickTiles.count() > 0) {
        sections.append({.key = QStringLiteral("hero"), .title = {}, .tier = {}, .capability = local, .kind = QStringLiteral("hero")});
    }
    // For you: the mixes and the rest of the history.
    QString tier = tr("For you");
    if (m_mixCards.count() > 0) {
        sections.append({.key = QStringLiteral("mixes"), .title = tr("Your mixes"), .tier = tier, .capability = local,
                         .kind = QStringLiteral("mixes"), .link = true});
        tier.clear();
    }
    if (m_listenAgain.count() > 0) {
        sections.append(
            {.key = QStringLiteral("listenAgain"), .title = tr("Listen Again"), .tier = tier, .capability = local,
             .kind = QStringLiteral("songs"), .link = true});
    }
    if (m_personalHome != nullptr) {
        QList<Section> personal = m_personalHome->sections();
        if (!personal.isEmpty() && m_mixCards.count() + m_listenAgain.count() == 0) {
            personal.first().tier = tr("For you");
        }
        sections.append(personal);
    }
    sections.append(online);
    // From your library.
    tier = tr("From your library");
    if (m_mostPlayed.count() >= MostPlayedMinimum) {
        sections.append(
            {.key = QStringLiteral("mostPlayed"), .title = tr("Most Played"), .tier = tier, .capability = local,
             .kind = QStringLiteral("songs"), .link = true});
        tier.clear();
    }
    if (m_liked.count() > 0) {
        sections.append(
            {.key = QStringLiteral("liked"), .title = tr("Your Liked Songs"), .tier = tier, .capability = local,
             .kind = QStringLiteral("songs"), .link = true});
        tier.clear();
    }
    if (m_recentlyAdded.count() > 0) {
        sections.append(
            {.key = QStringLiteral("recentlyAdded"), .title = tr("Recently Added"), .tier = tier, .capability = local,
             .kind = QStringLiteral("songs"), .link = true});
    }
    m_sections.setSections(std::move(sections));
}

QList<HomeSectionListModel::Section> HomeViewModel::onlineSections()
{
    using Section = HomeSectionListModel::Section;
    const bool isWorldHome = worldHome();
    // The addons' rows wait for the lists, so that all of them come in at once.
    if (isWorldHome && m_world->isReading()) {
        return m_world->sections();
    }
    // The app's own sections lead, whatever addons have beyond them.
    QList<Section> sections = isWorldHome ? m_world->sections() : QList<Section>();
    if (m_addonHome != nullptr) {
        sections.append(m_addonHome->sections());
    }
    sections = withPlacesKept(std::move(sections), m_onlineOrder);
    m_onlineOrder = keysOf(sections);
    return sections;
}

void HomeViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_player.currentTrack();
    const QString key = current ? core::catalogSourceKey(*current) : QString();
    for (TrackListModel* shelf : songShelves()) {
        shelf->setPlayingKey(key);
    }
}

TrackListModel* HomeViewModel::shelfNamed(const QString& shelf)
{
    if (shelf == QLatin1StringView("listenAgain")) {
        return &m_listenAgain;
    }
    if (shelf == QLatin1StringView("mostPlayed")) {
        return &m_mostPlayed;
    }
    if (shelf == QLatin1StringView("liked")) {
        return &m_liked;
    }
    if (shelf == QLatin1StringView("recentlyAdded")) {
        return &m_recentlyAdded;
    }
    if (shelf == core::melometa::DailyLists::TopSongs) {
        return worldSongs();
    }
    return addonSongs(shelf);
}

void HomeViewModel::playHero()
{
    if (m_hero) {
        // The whole history is the context, as Listen Again plays.
        m_actions.play(*m_hero, m_history);
    }
}

void HomeViewModel::startHeroRadio()
{
    if (m_hero) {
        m_actions.startMix(*m_hero);
    }
}

void HomeViewModel::prepareHeroMenu()
{
    if (m_hero) {
        m_trackMenu.prepare(*m_hero, m_history);
    }
}

void HomeViewModel::playSong(const QString& shelf, int row)
{
    TrackListModel* model = shelfNamed(shelf);
    if (model != nullptr && row >= 0 && row < model->count()) {
        m_actions.play(model->trackAt(row), model->tracks());
    }
}

void HomeViewModel::prepareSongMenu(const QString& shelf, int row)
{
    TrackListModel* model = shelfNamed(shelf);
    if (model != nullptr && row >= 0 && row < model->count()) {
        m_trackMenu.prepare(model->trackAt(row), model->tracks());
    }
}

void HomeViewModel::likeSong(const QString& shelf, int row)
{
    TrackListModel* model = shelfNamed(shelf);
    if (model != nullptr && row >= 0 && row < model->count()) {
        // The heart follows likedChanged; a refused like leaves it as it was.
        [[maybe_unused]] const std::optional<bool> liked = m_actions.toggleLike(model->trackAt(row));
    }
}

void HomeViewModel::openMood(int row)
{
    if (m_world != nullptr && row >= 0 && row < m_world->moods()->count()) {
        openTile(m_world->moods()->cardAt(row));
    }
}

void HomeViewModel::openGenre(int row)
{
    if (m_world != nullptr && row >= 0 && row < m_world->genres()->count()) {
        openTile(m_world->genres()->cardAt(row));
    }
}

void HomeViewModel::openDecade(int row)
{
    if (m_world != nullptr && row >= 0 && row < m_world->decades()->count()) {
        openTile(m_world->decades()->cardAt(row));
    }
}

void HomeViewModel::openTile(const CollectionCardModel::Card& tile)
{
    // The addons' tiles and a server's moods are shelves; a server's others
    // are its playlists.
    if (accountHome() && !tile.key.startsWith(core::home::ServedMoodPrefix)) {
        m_navigator.push(catalog_routes::routeForPlaylist(tile.key, tile.title));
        return;
    }
    m_navigator.push(catalog_routes::routeForShelf(tile.key, {.title = tile.title}));
}

void HomeViewModel::openCountry(int row)
{
    if (m_world == nullptr) {
        return;
    }
    if (const std::optional<Route> route = m_world->countries()->routeAt(row)) {
        m_navigator.push(*route);
    }
}

void HomeViewModel::openCollection(const QString& kind, const QString& key, const QString& title)
{
    m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), kind},
                                                     {QStringLiteral("key"), key},
                                                     {QStringLiteral("title"), title}}));
}

QString HomeViewModel::chartsTitle(const QString& key) const
{
    return m_feed != nullptr ? m_feed->chartsTitle(key) : QString();
}

void HomeViewModel::seeAll(const QString& shelf)
{
    // home.ts bindHome's "See all": the matching playlist page, or Library.
    if (shelf == QLatin1StringView("mixes")) {
        m_navigator.push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("playlists")},
                                                      {QStringLiteral("filter"), QStringLiteral("auto")}}));
    } else if (shelf == QLatin1StringView("listenAgain")) {
        m_navigator.push(Route(Route::Kind::Library, {{QStringLiteral("tab"), QStringLiteral("history")}}));
    } else if (shelf == QLatin1StringView("liked")) {
        openCollection(QStringLiteral("system"), QStringLiteral("smart-liked"), {});
    } else if (shelf == QLatin1StringView("mostPlayed")) {
        openCollection(QStringLiteral("system"), QStringLiteral("smart-most"), {});
    } else if (shelf == QLatin1StringView("recentlyAdded")) {
        openCollection(QStringLiteral("system"), QStringLiteral("smart-recent"), {});
    } else if (shelf == QLatin1StringView("genreCharts") || shelf == QLatin1StringView("cityCharts")) {
        // openCatalogCharts: every chart of the row on a page of its own.
        m_navigator.push(Route(Route::Kind::Charts, {{QStringLiteral("section"),
                                                      shelf == QLatin1StringView("cityCharts") ? QStringLiteral("cities")
                                                                                               : QStringLiteral("explore")}}));
    } else if (shelf == WorldHome::Countries) {
        m_navigator.push(Route(Route::Kind::AroundTheWorld));
    } else if (shelf == WorldHome::Moods) {
        m_navigator.push(Route(Route::Kind::Moods));
    } else if (shelf == WorldHome::Genres) {
        m_navigator.push(Route(Route::Kind::Genres));
    } else if (shelf == WorldHome::Decades) {
        m_navigator.push(Route(Route::Kind::Decades));
    } else if (m_feed != nullptr || m_world != nullptr || m_addonHome != nullptr) {
        const QString servedKey = m_feed != nullptr ? m_feed->keyOfList(shelf) : QString();
        m_navigator.push(catalog_routes::routeForShelf(servedKey.isEmpty() ? shelf : servedKey, lookOf(shelf)));
    }
}

catalog_routes::ShelfLook HomeViewModel::lookOf(const QString& shelf)
{
    CatalogCardModel* cards = catalogShelf(shelf);
    const core::catalog::CatalogItem* first = cards != nullptr ? cards->itemAt(0) : nullptr;
    // The account's own shelves go by other names on their pages.
    const bool keepsTitle = addonHome() || (m_feed != nullptr && m_feed->isNamedByApp(shelf));
    return {.title = keepsTitle ? m_sections.titleOf(shelf) : QString(),
            .type = first != nullptr ? first->type : core::catalog::ResourceType::Song};
}

QList<core::Track> HomeViewModel::tracksOf(const QString& kind, const QString& key)
{
    if (kind == QLatin1StringView("mix")) {
        const std::optional<core::HomeMix> mix = m_mixService.mix(key);
        return mix ? mix->tracks : QList<core::Track>{};
    }
    if (kind == QLatin1StringView("system")) {
        const std::optional<SystemPlaylist> system = systemPlaylist(key);
        return system ? m_library.loadTracksForQuery(system->query) : QList<core::Track>{};
    }
    return m_library.loadTracksForGroup(QStringLiteral("playlist"), key);
}

void HomeViewModel::playMix(int row)
{
    const QList<core::Track> tracks = tracksOf(QStringLiteral("mix"), m_mixCards.idAt(row));
    m_actions.playList(tracks);
}

void HomeViewModel::playQuickTile(int row)
{
    if (row < 0 || row >= m_quickTiles.count()) {
        return;
    }
    const CollectionCardModel::Card tile = m_quickTiles.cardAt(row);
    const QList<core::Track> tracks = tracksOf(tile.kind, tile.key);
    m_actions.playList(tracks);
}

void HomeViewModel::prepareMixMenu(int row)
{
    const QString id = m_mixCards.idAt(row);
    if (id.isEmpty()) {
        return;
    }
    m_menuKind = QStringLiteral("mix");
    m_menuKey = id;
    const std::optional<core::HomeMix> mix = m_mixService.mix(id);
    m_menuTitle = mix ? mix->title : QString();
    // home.ts openMixMenu: Play now, Play next, Add to queue, Shuffle,
    // Download, then Share.
    const bool songs = !tracksOf(m_menuKind, id).isEmpty();
    QList<MenuItemListModel::Item> items{
        {.id = QStringLiteral("play"), .label = tr("Play now"), .iconName = QStringLiteral("play"), .enabled = songs},
        {.id = QStringLiteral("next"), .label = tr("Play next"), .iconName = QStringLiteral("play-next"), .enabled = songs},
        {.id = QStringLiteral("queue"), .label = tr("Add to queue"), .iconName = QStringLiteral("queue-add"), .enabled = songs},
        {.id = QStringLiteral("shuffle"), .label = tr("Shuffle"), .iconName = QStringLiteral("shuffle"), .enabled = songs}};
    appendCollectionItems(items, songs);
    m_cardMenu.setItems(std::move(items));
}

void HomeViewModel::prepareQuickTileMenu(int row)
{
    if (row < 0 || row >= m_quickTiles.count()) {
        return;
    }
    const CollectionCardModel::Card tile = m_quickTiles.cardAt(row);
    m_menuKind = tile.kind;
    m_menuKey = tile.key;
    m_menuTitle = tile.title;
    // home.ts openQuickTileMenu: Open playlist, then Play now, Shuffle, Play
    // next, Add to queue, Download, then Share.
    const bool songs = !tracksOf(m_menuKind, m_menuKey).isEmpty();
    QList<MenuItemListModel::Item> items{
        {.id = QStringLiteral("open"), .label = tr("Open playlist"), .iconName = QStringLiteral("open")},
        {.id = QStringLiteral("play"), .label = tr("Play now"), .iconName = QStringLiteral("play"), .enabled = songs,
         .separatorBefore = true},
        {.id = QStringLiteral("shuffle"), .label = tr("Shuffle"), .iconName = QStringLiteral("shuffle"), .enabled = songs},
        {.id = QStringLiteral("next"), .label = tr("Play next"), .iconName = QStringLiteral("play-next"), .enabled = songs},
        {.id = QStringLiteral("queue"), .label = tr("Add to queue"), .iconName = QStringLiteral("queue-add"), .enabled = songs}};
    appendCollectionItems(items, songs);
    m_cardMenu.setItems(std::move(items));
}

void HomeViewModel::appendCollectionItems(QList<MenuItemListModel::Item>& items, bool songs) const
{
    // collectionDownloadAction: Download, in its own group, where songs can
    // be kept on this PC; then Share in a group of its own.
    if (m_download && songs && m_mode != nullptr && m_mode->capabilities().downloadSongs) {
        items.append({.id = QStringLiteral("download"), .label = tr("Download"), .iconName = QStringLiteral("download"),
                      .separatorBefore = true});
    }
    if (m_share != nullptr && m_share->available()) {
        items.append({.id = QStringLiteral("share"), .label = tr("Share"), .iconName = QStringLiteral("share"),
                      .enabled = songs, .separatorBefore = true});
    }
}

void HomeViewModel::triggerCardMenu(const QString& itemId)
{
    if (m_menuKey.isEmpty()) {
        return;
    }
    const QList<core::Track> tracks = tracksOf(m_menuKind, m_menuKey);
    if (itemId == QLatin1StringView("open")) {
        openCollection(m_menuKind, m_menuKey, m_menuTitle);
    } else if (itemId == QLatin1StringView("play")) {
        m_actions.playList(tracks);
    } else if (itemId == QLatin1StringView("shuffle")) {
        m_actions.shufflePlay(tracks);
    } else if (itemId == QLatin1StringView("next")) {
        m_actions.playAllNext(tracks);
    } else if (itemId == QLatin1StringView("queue")) {
        m_actions.addAllToQueue(tracks);
    } else if (itemId == QLatin1StringView("download") && m_download && !tracks.isEmpty()) {
        (void)m_download(m_menuTitle, {}, tracks.first().artworkUrl, tracks);
    } else if (itemId == QLatin1StringView("share") && m_share != nullptr && !tracks.isEmpty()) {
        m_share->share({.kind = core::share::ShareKind::List,
                        .title = m_menuTitle,
                        .artworkUrl = tracks.first().artworkUrl,
                        .tracks = tracks},
                       tr("Could not share this playlist."));
    }
}

} // namespace lmp::ui
