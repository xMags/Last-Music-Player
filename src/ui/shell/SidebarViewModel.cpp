#include "ui/shell/SidebarViewModel.h"
#include "core/app/PerfLog.h"

#include "core/db/DatabaseReader.h"
#include "core/library/CollectionActions.h"
#include "core/library/TrackActions.h"
#include "core/settings/SettingKeys.h"
#include "core/settings/SettingsStore.h"
#include "ui/library/PlaylistCoverArt.h"
#include "ui/navigation/Route.h"

namespace lmp::ui {

namespace {

namespace keys = core::settings::keys;

// The Liked Songs' key, and the places the playlists have here.
constexpr QLatin1StringView kLikedSongs{"smart-liked"};
constexpr QLatin1StringView kLikedPlace{"liked"};
constexpr QLatin1StringView kAllPlaylists{"playlists"};

QList<SidebarNavListModel::Item> mainViews(const SidebarViewModel::ShownViews& shown)
{
    QList<SidebarNavListModel::Item> views{
        {static_cast<int>(Route::Kind::Home), Navigator::tr("Home"), QStringLiteral("home")},
        {static_cast<int>(Route::Kind::Browse), Navigator::tr("Browse"), QStringLiteral("browse")},
    };
    if (shown.podcasts) {
        views.append({static_cast<int>(Route::Kind::Podcasts), Navigator::tr("Podcasts"), QStringLiteral("podcasts")});
    }
    if (shown.stations) {
        views.append({static_cast<int>(Route::Kind::Stations), Navigator::tr("Live radio"), QStringLiteral("stations")});
    }
    views.append({static_cast<int>(Route::Kind::Addons), Navigator::tr("Addons"), QStringLiteral("addons")});
    views.append({static_cast<int>(Route::Kind::Settings), Navigator::tr("Settings"), QStringLiteral("settings")});
    return views;
}

QList<SidebarNavListModel::Item> libraryPages(const SidebarViewModel::ShownViews& shown)
{
    constexpr int library = static_cast<int>(Route::Kind::Library);
    QList<SidebarNavListModel::Item> pages{
        {library, SidebarViewModel::tr("Recently added"), QStringLiteral("clock"), QStringLiteral("recent")},
        {library, SidebarViewModel::tr("Artists"), QStringLiteral("microphone"), QStringLiteral("artists")},
        {library, SidebarViewModel::tr("Albums"), QStringLiteral("album"), QStringLiteral("albums")},
    };
    if (shown.songs) {
        pages.append({library, SidebarViewModel::tr("Songs"), QStringLiteral("songs"), QStringLiteral("songs")});
    }
    if (shown.offline) {
        pages.append({static_cast<int>(Route::Kind::Offline), SidebarViewModel::tr("Downloads"),
                      QStringLiteral("download"), SidebarViewModel::DownloadsPage});
    }
    pages.append({library, SidebarViewModel::tr("History"), QStringLiteral("history"), QStringLiteral("history")});
    return pages;
}

} // namespace

SidebarViewModel::SidebarViewModel(Parts parts, QObject* parent)
    : QObject(parent)
    , m_navigator(parts.navigator)
    , m_reader(parts.reader)
    , m_actions(parts.actions)
    , m_navItems(mainViews({}))
    , m_libraryItems({})
    , m_settings(parts.settings)
    , m_active{.kind = static_cast<int>(Route::Kind::Home), .page = {}}
{
    if (m_settings != nullptr) {
        m_libraryOpen = m_settings->boolean(keys::SidebarLibraryOpen, true);
        m_playlistsOpen = m_settings->boolean(keys::SidebarPlaylistsOpen, true);
    }
    showLibraryItems();
    connect(&m_navigator, &Navigator::currentChanged, this, &SidebarViewModel::followNavigator);
    connect(&m_navigator, &Navigator::currentParamChanged, this, &SidebarViewModel::followNavigator);
    connect(&parts.collections, &core::CollectionActions::playlistsChanged, this,
            &SidebarViewModel::refreshPlaylists);
    connect(&m_actions, &core::TrackActions::playlistsChanged, this, &SidebarViewModel::refreshPlaylists);
    // A playlist's songs changed: its cover may have.
    connect(&m_actions, &core::TrackActions::playlistChanged, this, &SidebarViewModel::refreshPlaylists);
    followNavigator();
}

void SidebarViewModel::setShownViews(const ShownViews& shown)
{
    if (shown != m_shownViews) {
        m_shownViews = shown;
        m_navItems.setItems(mainViews(shown));
        showLibraryItems();
    }
}

void SidebarViewModel::showLibraryItems()
{
    const QList<SidebarNavListModel::Item> pages = libraryPages(m_shownViews);
    QList<MenuItemListModel::Item> menu;
    for (const SidebarNavListModel::Item& page : pages) {
        menu.append({.id = page.page, .label = page.label, .iconName = QStringLiteral("nav-") + page.iconName});
    }
    m_libraryItems.setItems(pages);
    m_libraryMenu.setItems(std::move(menu));
}

void SidebarViewModel::setLibraryOpen(bool open)
{
    if (open == m_libraryOpen) {
        return;
    }
    m_libraryOpen = open;
    if (m_settings != nullptr) {
        m_settings->setBoolean(keys::SidebarLibraryOpen, open);
    }
    emit foldsChanged();
}

void SidebarViewModel::setPlaylistsOpen(bool open)
{
    if (open == m_playlistsOpen) {
        return;
    }
    m_playlistsOpen = open;
    if (m_settings != nullptr) {
        m_settings->setBoolean(keys::SidebarPlaylistsOpen, open);
    }
    emit foldsChanged();
}

void SidebarViewModel::refreshPlaylists()
{
    if (m_playlistsReading) {
        // The read under way is out of date: its answer is dropped, and one
        // more read starts when it ends.
        ++m_playlistsGeneration;
        m_playlistsDirty = true;
        return;
    }
    startPlaylistsRead();
}

void SidebarViewModel::startPlaylistsRead()
{
    const std::uint64_t generation = ++m_playlistsGeneration;
    m_playlistsReading = true;
    const bool accountPlaylists = m_actions.accountPlaylistsActive();
    m_reader
        .read<SidebarPlaylistRead>([accountPlaylists](core::db::Database& database) {
            return readSidebarPlaylists(database, accountPlaylists, PlaylistLimit, CoverSongLimit);
        })
        .then(this, [this, generation](const SidebarPlaylistRead& read) {
            m_playlistsReading = false;
            if (generation == m_playlistsGeneration) {
                applyPlaylists(read);
            }
            if (m_playlistsDirty) {
                m_playlistsDirty = false;
                startPlaylistsRead();
            }
        });
}

void SidebarViewModel::applyPlaylists(const SidebarPlaylistRead& read)
{
    core::PerfScope perf("sidebar playlists applied");
    QList<SidebarPlaylistListModel::Item> items;
    for (qsizetype index = 0; index < read.playlists.size() && index < read.songs.size(); ++index) {
        const core::Track& playlist = read.playlists.at(index);
        const PlaylistCoverArt art = playlistCoverArt(read.songs.at(index), true);
        items.append({.id = playlist.sourceUrl,
                      .name = playlist.title,
                      .coverStyle = art.style,
                      .artworkUrl = art.image,
                      .collage = art.collage});
    }
    m_playlists.setItems(std::move(items));
}

void SidebarViewModel::openLibraryPage(const QString& page)
{
    if (page == DownloadsPage) {
        m_navigator.openView(static_cast<int>(Route::Kind::Offline));
        return;
    }
    m_navigator.push(Route(Route::Kind::Library, {{QStringLiteral("tab"), page}}));
}

void SidebarViewModel::openPlaylist(int row)
{
    const QModelIndex index = m_playlists.index(row);
    if (!index.isValid()) {
        return;
    }
    m_navigator.push(Route(Route::Kind::Collection,
                           {{QStringLiteral("kind"), QStringLiteral("playlist")},
                            {QStringLiteral("key"), index.data(SidebarPlaylistListModel::PlaylistIdRole).toString()},
                            {QStringLiteral("title"), index.data(SidebarPlaylistListModel::NameRole).toString()}}));
}

void SidebarViewModel::openLiked()
{
    m_navigator.push(Route(Route::Kind::Collection, {{QStringLiteral("kind"), QStringLiteral("system")},
                                                     {QStringLiteral("key"), kLikedSongs},
                                                     {QStringLiteral("title"), tr("Liked Songs")}}));
}

void SidebarViewModel::openAllPlaylists()
{
    openLibraryPage(kAllPlaylists);
}

void SidebarViewModel::openView(int kind)
{
    m_navigator.openView(kind);
}

bool SidebarViewModel::activeInLibrary() const
{
    return m_active.kind == static_cast<int>(Route::Kind::Offline)
        || (m_active.kind == static_cast<int>(Route::Kind::Library) && m_active.page != kAllPlaylists);
}

std::optional<SidebarViewModel::Place> SidebarViewModel::placeOf(const Route& route)
{
    const int kind = static_cast<int>(route.kind());
    if (route.kind() == Route::Kind::Library) {
        return Place{.kind = kind, .page = route.param(QStringLiteral("tab"))};
    }
    if (route.kind() == Route::Kind::Offline) {
        return Place{.kind = kind, .page = DownloadsPage};
    }
    if (route.isMainView()) {
        return Place{.kind = kind, .page = {}};
    }
    if (route.kind() != Route::Kind::Collection) {
        return std::nullopt;
    }
    const QString collection = route.param(QStringLiteral("kind"));
    const QString key = route.param(QStringLiteral("key"));
    if (collection == QLatin1StringView("system") && key == kLikedSongs) {
        return Place{.kind = kind, .page = kLikedPlace};
    }
    return collection == QLatin1StringView("playlist") ? std::optional(Place{.kind = kind, .page = key}) : std::nullopt;
}

void SidebarViewModel::followNavigator()
{
    const QList<Route> routes = m_navigator.routes();
    for (auto route = routes.crbegin(); route != routes.crend(); ++route) {
        const std::optional<Place> place = placeOf(*route);
        if (!place) {
            continue;
        }
        if (*place != m_active) {
            m_active = *place;
            emit activeChanged();
        }
        return;
    }
}

} // namespace lmp::ui
