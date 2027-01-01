#include "ui/library/LibraryViewModel.h"

#include "ui/share/ShareController.h"

#include "core/mode/ModeService.h"

#include <QCollator>
#include <QDateTime>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

#include <algorithm>
#include <iterator>
#include <memory>
#include <numeric>
#include <tuple>
#include <utility>

#include "core/db/GroupQueries.h"
#include "core/db/LibraryQueries.h"
#include "core/library/ArtistFollowService.h"
#include "core/library/CollectionActions.h"
#include "core/library/HomeMixService.h"
#include "core/library/LibraryScanner.h"
#include "core/library/TrackActions.h"
#include "core/model/ArtistIdentity.h"
#include "core/model/CatalogSourceKey.h"
#include "core/playback/PlayerController.h"
#include "ui/library/LibraryCards.h"
#include "ui/library/SystemPlaylists.h"
#include "ui/navigation/Navigator.h"
#include "ui/navigation/Route.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "core/text/StoredTexts.h"
#include "ui/tracks/QueryTrackSource.h"
#include "ui/tracks/TrackMenuController.h"

namespace lmp::ui {

namespace {

namespace keys = core::settings::keys;
using core::text::shownText;

constexpr QLatin1StringView kRecent{"recent"};
constexpr QLatin1StringView kArtists{"artists"};
constexpr QLatin1StringView kAlbums{"albums"};
constexpr QLatin1StringView kSongs{"songs"};
constexpr QLatin1StringView kPlaylists{"playlists"};

const QStringList kTabs{kRecent, kArtists, kAlbums, kSongs, kPlaylists};

// The orders of each page as they are saved, the usual one first.
const QStringList kAlbumSorts{QStringLiteral("DateAdded"), QStringLiteral("Title"), QStringLiteral("Artist")};
const QStringList kArtistSorts{QStringLiteral("Title"), QStringLiteral("SongCount")};
const QStringList kSongSorts{QStringLiteral("DateAdded"), QStringLiteral("Title"),    QStringLiteral("Artist"),
                             QStringLiteral("Album"),     QStringLiteral("Genre"),    QStringLiteral("Duration"),
                             QStringLiteral("Liked"),     QStringLiteral("MostPlayed")};

constexpr QLatin1StringView kAsList{"list"};
constexpr QLatin1StringView kAsCovers{"covers"};

constexpr QLatin1StringView kAllSongs{"all"};
constexpr QLatin1StringView kOwnFiles{"files"};
constexpr QLatin1StringView kDownloads{"downloads"};
const QStringList kSongsShown{kAllSongs, kOwnFiles, kDownloads};

// TrackQuery's word for the songs shown.
[[nodiscard]] QString scopeOf(const QString& songsShown)
{
    if (songsShown == kOwnFiles) {
        return QStringLiteral("OwnFiles");
    }
    return songsShown == kDownloads ? QStringLiteral("Downloads") : QStringLiteral("All");
}

[[nodiscard]] QString sortLabel(const QString& page, const QString& sort)
{
    if (sort == QLatin1StringView("DateAdded")) {
        return LibraryViewModel::tr("Recently added");
    }
    if (sort == QLatin1StringView("Title")) {
        return page == kArtists ? LibraryViewModel::tr("Name") : LibraryViewModel::tr("Title");
    }
    if (sort == QLatin1StringView("Artist")) {
        return LibraryViewModel::tr("Artist");
    }
    if (sort == QLatin1StringView("Album")) {
        return LibraryViewModel::tr("Album");
    }
    if (sort == QLatin1StringView("Genre")) {
        return LibraryViewModel::tr("Genre");
    }
    if (sort == QLatin1StringView("Duration")) {
        return LibraryViewModel::tr("Time");
    }
    if (sort == QLatin1StringView("Liked")) {
        return LibraryViewModel::tr("Liked");
    }
    return sort == QLatin1StringView("SongCount") ? LibraryViewModel::tr("Most songs")
                                                  : LibraryViewModel::tr("Most played");
}

[[nodiscard]] QString savedChoice(const core::SettingsStore* settings, QLatin1StringView key, const QStringList& choices)
{
    const QString saved = settings != nullptr ? settings->string(key) : QString();
    return choices.contains(saved) ? saved : choices.first();
}

[[nodiscard]] QCollator nameOrder()
{
    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    return collator;
}

} // namespace

LibraryViewModel::LibraryViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_library(parts.library)
    , m_groups(parts.groups)
    , m_actions(parts.actions)
    , m_mixes(parts.mixes)
    , m_player(parts.player)
    , m_trackMenu(parts.trackMenu)
    , m_navigator(parts.navigator)
    , m_mode(parts.mode)
    , m_follows(parts.follows)
    , m_share(parts.share)
    , m_download(std::move(parts.download))
    , m_settings(parts.settings)
{
    m_tab = savedTab();
    m_albumsSort = savedChoice(m_settings, keys::LibraryAlbumsSort, kAlbumSorts);
    m_artistsSort = savedChoice(m_settings, keys::LibraryArtistsSort, kArtistSorts);
    m_songsSort = savedChoice(m_settings, keys::LibrarySongsSort, kSongSorts);
    m_songsChoice = savedChoice(m_settings, keys::LibrarySongsShown, kSongsShown);
    m_songsShown = m_songsChoice;
    if (m_settings != nullptr) {
        m_songsReversed = m_settings->boolean(keys::LibrarySongsReversed, false);
        m_songsAsCovers = m_settings->boolean(keys::LibrarySongsCovers, false);
    }
    connect(&m_player, &core::PlayerController::currentTrackChanged, this, &LibraryViewModel::followPlayer);
    connect(&m_actions, &core::TrackActions::likedChanged, this, &LibraryViewModel::onLiked);
    connect(&m_actions, &core::TrackActions::playlistsChanged, this, &LibraryViewModel::readPlaylists);
    connect(&m_actions, &core::TrackActions::playlistChanged, this, &LibraryViewModel::readPlaylists);
    connect(&parts.collections, &core::CollectionActions::playlistsChanged, this, &LibraryViewModel::readPlaylists);
    connect(&m_mixes, &core::HomeMixService::mixesChanged, this, &LibraryViewModel::readPlaylists);
    connect(&parts.collections, &core::CollectionActions::albumsChanged, this, &LibraryViewModel::readAlbums);
    connect(&parts.scanner, &core::LibraryScanner::finished, this, &LibraryViewModel::refresh);
    connect(&parts.scanner, &core::LibraryScanner::pruned, this, &LibraryViewModel::refresh);
    connect(&m_navigator, &Navigator::currentChanged, this, &LibraryViewModel::followNavigator);
    if (m_follows != nullptr) {
        connect(m_follows, &core::ArtistFollowService::followChanged, this, &LibraryViewModel::readArtists);
    }
    // A song menu's Go to album and Go to artist open the library's pages.
    connect(&m_actions, &core::TrackActions::albumRequested, this, [this](const core::Track& track) {
        // Online albums open from the catalogue or the provider (CompositionRoot).
        if (m_actions.albumPageSource(track) != core::TrackActions::PageSource::Library) {
            return;
        }
        // The library lists songs without an album under this name.
        const QString album = track.album.isEmpty() ? QStringLiteral("Unknown Album") : track.album;
        m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), QStringLiteral("album")},
                                                         {QStringLiteral("key"), album},
                                                         {QStringLiteral("title"), shownText(album)}}));
    });
    connect(&m_actions, &core::TrackActions::artistRequested, this, [this](const core::Track& track) {
        // Online artists open from the catalogue or the provider (CompositionRoot).
        if (m_actions.artistPageSource(track) != core::TrackActions::PageSource::Library) {
            return;
        }
        const QString artist = track.artist.isEmpty() ? QStringLiteral("Unknown Artist") : track.artist;
        m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), QStringLiteral("artist")},
                                                         {QStringLiteral("key"), artist},
                                                         {QStringLiteral("title"), shownText(artist)}}));
    });
}

void LibraryViewModel::followNavigator()
{
    const Route route = m_navigator.current();
    if (route.kind() != Route::Kind::Library) {
        return;
    }
    // Each history entry keeps its own page; Library opened without one shows
    // the page last opened, and its entry says which from then on.
    const QString named = route.param(QStringLiteral("tab"));
    const QString tab = kTabs.contains(named) ? named : savedTab();
    m_navigator.setCurrentParam(QStringLiteral("tab"), tab);
    const bool onlyMixes = tab == kPlaylists && route.param(QStringLiteral("filter")) == QLatin1StringView("auto");
    if (onlyMixes != m_onlyMixes) {
        m_onlyMixes = onlyMixes;
        emit tabChanged();
    }
    showTab(tab);
    readPage(tab);
    updateEmpty();
    emit contentChanged();
}

void LibraryViewModel::setTab(const QString& tab)
{
    if (!kTabs.contains(tab) || tab == m_tab) {
        return;
    }
    m_navigator.setCurrentParam(QStringLiteral("tab"), tab);
    showTab(tab);
    readPage(tab);
    emit contentChanged();
}

void LibraryViewModel::showTab(const QString& tab)
{
    if (tab == m_tab) {
        return;
    }
    const QString left = std::exchange(m_tab, tab);
    saveChoice(keys::LibraryTab, tab);
    emit tabChanged();
    if (!m_findText.isEmpty()) {
        m_findText.clear();
        emit findTextChanged();
        readPage(left);
    }
}

QString LibraryViewModel::savedTab() const
{
    const QString tab = m_settings != nullptr ? m_settings->string(keys::LibraryTab) : QString();
    return kTabs.contains(tab) ? tab : QString(kRecent);
}

QString LibraryViewModel::title() const
{
    if (m_tab == kArtists) {
        return tr("Artists");
    }
    if (m_tab == kAlbums) {
        return tr("Albums");
    }
    if (m_tab == kSongs) {
        return m_songsShown == kDownloads ? tr("Downloaded songs")
            : m_songsShown == kOwnFiles   ? tr("Your own files")
                                          : tr("Songs");
    }
    if (m_tab == kPlaylists) {
        return m_onlyMixes ? tr("Made for you") : tr("Playlists");
    }
    return tr("Recently added");
}

void LibraryViewModel::setFindText(const QString& text)
{
    if (text == m_findText) {
        return;
    }
    m_findText = text;
    emit findTextChanged();
    readPage(m_tab);
    emit contentChanged();
}

QString LibraryViewModel::searchFor(const QString& page) const
{
    return page == m_tab ? m_findText.trimmed() : QString();
}

bool LibraryViewModel::isFound(const CollectionCardModel::Card& card) const
{
    const QString text = m_findText.trimmed();
    return card.title.contains(text, Qt::CaseInsensitive) || card.subtitle.contains(text, Qt::CaseInsensitive);
}

QList<CollectionCardModel::Card> LibraryViewModel::found(const QList<CollectionCardModel::Card>& cards) const
{
    QList<CollectionCardModel::Card> matches;
    std::copy_if(cards.cbegin(), cards.cend(), std::back_inserter(matches),
                 [this](const CollectionCardModel::Card& card) { return isFound(card); });
    return matches;
}

void LibraryViewModel::saveChoice(QLatin1StringView key, const QString& value)
{
    if (m_settings != nullptr) {
        m_settings->setString(key, value);
    }
}

void LibraryViewModel::sortBy(const QString& sort)
{
    if (m_tab == kAlbums && kAlbumSorts.contains(sort)) {
        m_albumsSort = sort;
        saveChoice(keys::LibraryAlbumsSort, sort);
    } else if (m_tab == kArtists && kArtistSorts.contains(sort)) {
        m_artistsSort = sort;
        saveChoice(keys::LibraryArtistsSort, sort);
    } else if (m_tab == kSongs && kSongSorts.contains(sort)) {
        m_songsReversed = sort == m_songsSort && !m_songsReversed;
        m_songsSort = sort;
        saveChoice(keys::LibrarySongsSort, sort);
        if (m_settings != nullptr) {
            m_settings->setBoolean(keys::LibrarySongsReversed, m_songsReversed);
        }
    } else {
        return;
    }
    emit sortChanged();
    readPage(m_tab);
}

bool LibraryViewModel::canDownload() const
{
    return m_download && m_mode != nullptr && m_mode->capabilities().downloadSongs;
}

bool LibraryViewModel::prepareSortMenu()
{
    const QStringList sorts = m_tab == kAlbums ? kAlbumSorts
        : m_tab == kArtists                    ? kArtistSorts
        : m_tab == kSongs                      ? kSongSorts
                                               : QStringList();
    const QString chosen = m_tab == kAlbums ? m_albumsSort
        : m_tab == kArtists                 ? m_artistsSort
                                            : m_songsSort;
    const auto tick = [](bool on) { return on ? QStringLiteral("check") : QString(); };

    QList<MenuItemListModel::Item> items;
    for (const QString& sort : sorts) {
        items.append({.id = sort, .label = sortLabel(m_tab, sort), .iconName = tick(sort == chosen)});
    }
    if (m_tab == kSongs) {
        if (canNarrowSongs()) {
            items.append({.id = kAllSongs, .label = tr("All songs"), .iconName = tick(m_songsShown == kAllSongs),
                          .separatorBefore = true});
            items.append({.id = kOwnFiles, .label = tr("Your own files"), .iconName = tick(m_songsShown == kOwnFiles)});
            if (!listsAccountSongs()) {
                items.append({.id = kDownloads, .label = tr("Downloaded songs"),
                              .iconName = tick(m_songsShown == kDownloads)});
            }
        }
        items.append({.id = kAsList, .label = tr("List"), .iconName = tick(!m_songsAsCovers), .separatorBefore = true});
        items.append({.id = kAsCovers, .label = tr("Covers"), .iconName = tick(m_songsAsCovers)});
    }
    m_sortMenu.setItems(items);
    return !items.isEmpty();
}

void LibraryViewModel::chooseSort(const QString& itemId)
{
    if (itemId == kAsList || itemId == kAsCovers) {
        setSongsAsCovers(itemId == kAsCovers);
        return;
    }
    if (kSongsShown.contains(itemId)) {
        showSongs(itemId);
        return;
    }
    // Only a column's head turns an order round.
    if (m_tab != kSongs || itemId != m_songsSort) {
        sortBy(itemId);
    }
}

void LibraryViewModel::setSongsAsCovers(bool covers)
{
    if (covers == m_songsAsCovers) {
        return;
    }
    m_songsAsCovers = covers;
    if (m_settings != nullptr) {
        m_settings->setBoolean(keys::LibrarySongsCovers, covers);
    }
    emit sortChanged();
}

bool LibraryViewModel::canNarrowSongs()
{
    if (m_songsShown != kAllSongs) {
        return true;
    }
    core::db::TrackQuery part;
    part.includeRemote = false;
    part.scope = scopeOf(listsAccountSongs() ? kOwnFiles : kDownloads);
    part.limit = 1;
    return m_library.loadTrackPage(part).totalCount > 0;
}

bool LibraryViewModel::listsAccountSongs() const
{
    return m_mode != nullptr && m_mode->accountSelected();
}

void LibraryViewModel::showSongs(const QString& which)
{
    if (which == m_songsShown) {
        return;
    }
    m_songsChoice = which;
    saveChoice(keys::LibrarySongsShown, which);
    readSongs();
    emit contentChanged();
}

void LibraryViewModel::refresh()
{
    // Today's mixes (made again once a day).
    m_mixes.refresh();
    readPlaylists();
    readAlbums();
    readArtists();
    readSongs();
    updateEmpty();
    emit contentChanged();
}

void LibraryViewModel::followLibrary()
{
    if (m_navigator.current().kind() != Route::Kind::Library) {
        return;
    }
    readPage(m_tab);
    updateEmpty();
    emit contentChanged();
}

void LibraryViewModel::updateEmpty()
{
    // "Your library is empty" offers to choose a music folder, which says
    // nothing about an account's library: that lives on the account. On this
    // PC it shows only with no songs, plays, albums or playlists of its own.
    if (m_mode != nullptr && m_mode->accountSelected()) {
        m_empty = false;
        return;
    }
    core::db::TrackQuery songs;
    songs.includeRemote = false;
    songs.limit = 1;
    core::db::TrackQuery played;
    played.filter = QStringLiteral("History");
    played.limit = 1;
    m_empty = m_library.loadTrackPage(songs).totalCount == 0 && m_library.loadTrackPage(played).totalCount == 0
        && m_groups.loadAlbums().isEmpty() && m_actions.playlists().isEmpty();
}

void LibraryViewModel::readPage(const QString& page)
{
    if (page == kArtists) {
        readArtists();
    } else if (page == kSongs) {
        readSongs();
    } else if (page == kPlaylists) {
        m_mixes.refresh();
        readPlaylists();
    } else {
        // Recently added and Albums show the same albums.
        readAlbums();
    }
}

void LibraryViewModel::readPlaylists()
{
    const QList<CollectionCardModel::Card> playlists = libraryPlaylists(m_library, m_actions);
    const QList<CollectionCardModel::Card> mixes = libraryMixes(m_mixes);
    m_playlists.setCards(m_tab == kPlaylists ? found(playlists) : playlists);
    m_mixCards.setCards(m_tab == kPlaylists ? found(mixes) : mixes);
}

void LibraryViewModel::readAlbums()
{
    QList<LibraryCard> albums = libraryAlbums(m_groups);
    if (m_tab == kAlbums || m_tab == kRecent) {
        albums.removeIf([this](const LibraryCard& album) { return !isFound(album.card); });
    }

    std::stable_sort(albums.begin(), albums.end(),
                     [](const LibraryCard& a, const LibraryCard& b) { return a.addedAt > b.addedAt; });
    std::array<QList<CollectionCardModel::Card>, std::tuple_size_v<decltype(m_recent)>> recent;
    const QDateTime now = QDateTime::currentDateTime();
    for (const LibraryCard& album : std::as_const(albums).first(std::min<qsizetype>(albums.size(), RecentLimit))) {
        recent.at(static_cast<std::size_t>(addedWhen(album.addedAt, now))).append(album.card);
    }
    for (std::size_t group = 0; group < recent.size(); ++group) {
        m_recent.at(group).setCards(recent.at(group));
    }

    if (m_albumsSort != QLatin1StringView("DateAdded")) {
        const QCollator names = nameOrder();
        const bool byArtist = m_albumsSort == QLatin1StringView("Artist");
        std::stable_sort(albums.begin(), albums.end(), [&names, byArtist](const LibraryCard& a, const LibraryCard& b) {
            const int artists = byArtist ? names.compare(a.card.subtitle, b.card.subtitle) : 0;
            return artists != 0 ? artists < 0 : names.compare(a.card.title, b.card.title) < 0;
        });
    }
    QList<CollectionCardModel::Card> cards;
    for (const LibraryCard& album : std::as_const(albums)) {
        cards.append(album.card);
    }
    m_albums.setCards(cards);
}

void LibraryViewModel::readArtists()
{
    // The library lists them by how many songs they have.
    QList<LibraryCard> artists = libraryArtists(m_groups);
    if (m_artistsSort == QLatin1StringView("Title")) {
        const QCollator names = nameOrder();
        std::stable_sort(artists.begin(), artists.end(), [&names](const LibraryCard& a, const LibraryCard& b) {
            return names.compare(a.card.title, b.card.title) < 0;
        });
    }
    const QSet<QString> favourites = m_follows != nullptr ? m_follows->followedOnThisPc() : QSet<QString>();
    QList<CollectionCardModel::Card> cards;
    for (const LibraryCard& artist : std::as_const(artists)) {
        CollectionCardModel::Card card = artist.card;
        card.followed = favourites.contains(core::artistIdentityKey({.name = card.key}));
        cards.append(card);
    }
    m_artists.setCards(m_tab == kArtists ? found(cards) : cards);
}

QVariantList LibraryViewModel::recentGroups()
{
    const QStringList titles{tr("Today"), tr("This week"), tr("This month"), tr("Earlier")};
    QVariantList groups;
    for (std::size_t group = 0; group < m_recent.size(); ++group) {
        groups.append(QVariantMap{{QStringLiteral("title"), titles.at(static_cast<qsizetype>(group))},
                                  {QStringLiteral("cards"), QVariant::fromValue(&m_recent.at(group))}});
    }
    return groups;
}

int LibraryViewModel::recentCount() const
{
    return std::accumulate(m_recent.cbegin(), m_recent.cend(), 0,
                           [](int count, const CollectionCardModel& group) { return count + group.count(); });
}

void LibraryViewModel::readSongs()
{
    // An account's downloads have a page of their own.
    const QString shown = listsAccountSongs() && m_songsChoice == kDownloads ? QString(kAllSongs) : m_songsChoice;
    if (std::exchange(m_songsShown, shown) != shown) {
        // The page is named after what it shows.
        emit tabChanged();
    }

    core::db::TrackQuery query;
    query.sort = m_songsSort;
    query.reversed = m_songsReversed;
    query.searchText = searchFor(kSongs);
    query.searchGenre = true;
    query.withPlays = true;
    query.scope = scopeOf(m_songsShown);
    // Without an account these are the files on this PC: songs only played
    // online reach the library through the other pages.
    query.includeRemote = listsAccountSongs() && m_songsShown == kAllSongs;
    // The same songs after a change keep their scroll place; another sort,
    // search or choice starts at its top.
    auto source = std::make_shared<QueryTrackSource>(m_library, query);
    if (std::exchange(m_songsQuery, query) == query) {
        m_songs.updateSource(std::move(source));
    } else {
        m_songs.setSource(std::move(source));
    }
    followPlayer();
}

TrackListModel* LibraryViewModel::listNamed(const QString& list)
{
    return list == QLatin1StringView("songs") ? &m_songs : nullptr;
}

void LibraryViewModel::openCard(const QString& list, int row)
{
    const CollectionCardModel* model = list == QLatin1StringView("playlists") ? &m_playlists
        : list == QLatin1StringView("mixes")                                  ? &m_mixCards
        : list == QLatin1StringView("albums")                                 ? &m_albums
        : list == QLatin1StringView("artists")                                ? &m_artists
                                                                              : nullptr;
    if (model == nullptr || row < 0 || row >= model->count()) {
        return;
    }
    const CollectionCardModel::Card card = model->cardAt(row);
    openCollection(card.kind, card.key, card.title);
}

void LibraryViewModel::openCollection(const QString& kind, const QString& key, const QString& title)
{
    m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), kind},
                                                     {QStringLiteral("key"), key},
                                                     {QStringLiteral("title"), title}}));
}

void LibraryViewModel::playCollection(const QString& kind, const QString& key)
{
    const QList<core::Track> tracks = tracksOf(kind, key);
    if (!tracks.isEmpty()) {
        m_actions.playList(tracks);
    }
}

void LibraryViewModel::prepareCollectionMenu(const QString& kind, const QString& key, const QString& title)
{
    m_menuKind = kind;
    m_menuKey = key;
    m_menuTitle = title;
    const bool songs = !tracksOf(kind, key).isEmpty();
    QList<MenuItemListModel::Item> items{
        {.id = QStringLiteral("play"), .label = tr("Play now"), .iconName = QStringLiteral("play"), .enabled = songs},
        {.id = QStringLiteral("next"), .label = tr("Play next"), .iconName = QStringLiteral("play-next"), .enabled = songs},
        {.id = QStringLiteral("queue"), .label = tr("Add to queue"), .iconName = QStringLiteral("queue-add"), .enabled = songs},
        {.id = QStringLiteral("shuffle"), .label = tr("Shuffle"), .iconName = QStringLiteral("shuffle"), .enabled = songs}};
    // collectionDownloadAction: Download in its own group where songs can
    // be kept on this PC; then Share in a group of its own.
    if (songs && canDownload()) {
        items.append({.id = QStringLiteral("download"), .label = tr("Download"), .iconName = QStringLiteral("download"),
                      .separatorBefore = true});
    }
    if (m_share != nullptr && m_share->available()) {
        items.append({.id = QStringLiteral("share"), .label = tr("Share"), .iconName = QStringLiteral("share"),
                      .enabled = songs, .separatorBefore = true});
    }
    m_cardMenu.setItems(std::move(items));
}

bool LibraryViewModel::prepareArtistMenu(const QString& name, bool followed)
{
    if (name.trimmed().isEmpty()) {
        return false;
    }
    m_menuKind = QStringLiteral("artist");
    m_menuKey = name;
    m_menuTitle = name;
    const bool songs = !tracksOf(m_menuKind, m_menuKey).isEmpty();
    QList<MenuItemListModel::Item> items{
        {.id = QStringLiteral("play"), .label = tr("Play saved tracks"), .iconName = QStringLiteral("play"), .enabled = songs},
        {.id = QStringLiteral("next"), .label = tr("Play saved tracks next"), .iconName = QStringLiteral("play-next"),
         .enabled = songs},
        {.id = QStringLiteral("queue"), .label = tr("Add saved tracks to queue"), .iconName = QStringLiteral("queue-add"),
         .enabled = songs},
        {.id = QStringLiteral("shuffle"), .label = tr("Shuffle saved tracks"), .iconName = QStringLiteral("shuffle"),
         .enabled = songs}};
    if (songs && canDownload()) {
        items.append({.id = QStringLiteral("download"), .label = tr("Download saved tracks"),
                      .iconName = QStringLiteral("download")});
    }
    items.append(followed ? MenuItemListModel::Item{.id = QStringLiteral("follow"),
                                                    .label = tr("Remove from favourites"),
                                                    .iconName = QStringLiteral("star-fill"),
                                                    .danger = true,
                                                    .separatorBefore = true}
                          : MenuItemListModel::Item{.id = QStringLiteral("follow"),
                                                    .label = tr("Add to favourites"),
                                                    .iconName = QStringLiteral("star"),
                                                    .separatorBefore = true});
    items.append({.id = QStringLiteral("details"), .label = tr("View artist"), .iconName = QStringLiteral("person")});
    m_cardMenu.setItems(std::move(items));
    return true;
}

void LibraryViewModel::triggerCardMenu(const QString& itemId)
{
    if (m_menuKey.isEmpty()) {
        return;
    }
    const QList<core::Track> tracks = tracksOf(m_menuKind, m_menuKey);
    if (tracks.isEmpty()) {
        return;
    }
    if (itemId == QLatin1StringView("play")) {
        m_actions.playList(tracks);
    } else if (itemId == QLatin1StringView("next")) {
        m_actions.playAllNext(tracks);
    } else if (itemId == QLatin1StringView("queue")) {
        m_actions.addAllToQueue(tracks);
    } else if (itemId == QLatin1StringView("shuffle")) {
        m_actions.shufflePlay(tracks);
    } else if (itemId == QLatin1StringView("download") && m_download) {
        (void)m_download(m_menuTitle, {}, tracks.first().artworkUrl, tracks);
    } else if (itemId == QLatin1StringView("share") && m_share != nullptr) {
        m_share->share({.kind = core::share::ShareKind::List,
                        .title = m_menuTitle,
                        .artworkUrl = tracks.first().artworkUrl,
                        .tracks = tracks},
                       tr("Could not share this playlist."));
    }
}

QList<core::Track> LibraryViewModel::tracksOf(const QString& kind, const QString& key)
{
    if (kind == QLatin1StringView("mix")) {
        const std::optional<core::HomeMix> mix = m_mixes.mix(key);
        return mix ? mix->tracks : QList<core::Track>{};
    }
    if (kind == QLatin1StringView("system")) {
        const std::optional<SystemPlaylist> system = systemPlaylist(key);
        return system ? m_library.loadTracksForQuery(system->query) : QList<core::Track>{};
    }
    if (kind == QLatin1StringView("artist")) {
        return m_library.loadTracksForGroup(kind, key);
    }
    // Playlists, albums and genres: the songs their page lists, in its order.
    core::db::TrackQuery query;
    query.groupKind = kind;
    query.groupKey = key;
    return m_library.loadTracksForQuery(query);
}

void LibraryViewModel::playSong(const QString& list, int row)
{
    TrackListModel* model = listNamed(list);
    if (model == nullptr || row < 0 || row >= model->count()) {
        return;
    }
    // The whole list is the context, as the current app queued the visible list.
    model->fetchAll();
    m_actions.play(model->trackAt(row), model->tracks());
}

void LibraryViewModel::likeSong(const QString& list, int row)
{
    TrackListModel* model = listNamed(list);
    if (model != nullptr && row >= 0 && row < model->count()) {
        [[maybe_unused]] const std::optional<bool> liked = m_actions.toggleLike(model->trackAt(row));
    }
}

void LibraryViewModel::prepareSongMenu(const QString& list, int row)
{
    TrackListModel* model = listNamed(list);
    if (model == nullptr || row < 0 || row >= model->count()) {
        return;
    }
    m_trackMenu.prepare(model->trackAt(row), model->tracks());
}

void LibraryViewModel::followPlayer()
{
    const std::optional<core::Track>& current = m_player.currentTrack();
    m_songs.setPlayingKey(current ? core::catalogSourceKey(*current) : QString());
}

void LibraryViewModel::onLiked(const QString& sourceKey, bool liked)
{
    m_songs.setLiked(sourceKey, liked);
    readPlaylists();
}

} // namespace lmp::ui
