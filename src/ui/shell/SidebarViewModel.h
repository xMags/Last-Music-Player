#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <optional>

#include "ui/menus/MenuItemListModel.h"
#include "ui/navigation/Navigator.h"
#include "ui/shell/SidebarListModels.h"
#include "ui/shell/SidebarPlaylistRead.h"

namespace lmp::core::db {
class DatabaseReader;
} // namespace lmp::core::db

namespace lmp::core {
class CollectionActions;
class SettingsStore;
class TrackActions;
} // namespace lmp::core

namespace lmp::ui {

// The left sidebar (`App.sidebar`): navigation items with the active one and
// Library with its pages, and the playlists (the profile card is App.profile).
// Library and Playlists fold; how the user left them is kept. The active item is
// the last page of the history that has a place here, so catalogue pages leave
// it as it was and Back is right as well.
//
// The playlists (main.ts renderSidebarPlaylists): every one, Liked Songs, then
// the user's playlists on this PC (the account's join with account sync), at
// most 50. The list follows playlists as they are made, renamed and deleted, and
// each row shows the playlist's cover mosaic from its first songs, read again
// when its songs change.
class SidebarViewModel : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Provided by App.sidebar")

    Q_PROPERTY(lmp::ui::SidebarNavListModel* navItems READ navItems CONSTANT FINAL)
    // Podcasts and live radio, below Library; empty without a source of them.
    Q_PROPERTY(lmp::ui::SidebarNavListModel* broadcastItems READ broadcastItems CONSTANT FINAL)
    Q_PROPERTY(lmp::ui::SidebarPlaylistListModel* playlists READ playlists CONSTANT FINAL)
    // Library's pages; Downloads is one of them here.
    Q_PROPERTY(lmp::ui::SidebarNavListModel* libraryItems READ libraryItems CONSTANT FINAL)
    // The same pages as a menu, for the sidebar without labels.
    Q_PROPERTY(lmp::ui::MenuItemListModel* libraryMenu READ libraryMenu CONSTANT FINAL)
    Q_PROPERTY(int activeKind READ activeKind NOTIFY activeChanged FINAL)
    // The page lit under Library or Playlists: the "page" of a library item,
    // "playlists", "liked" or a playlist's id. Empty while a main view is lit.
    Q_PROPERTY(QString activePage READ activePage NOTIFY activeChanged FINAL)
    // The lit page is one of Library's, so the folded row stands for it.
    Q_PROPERTY(bool activeInLibrary READ activeInLibrary NOTIFY activeChanged FINAL)
    Q_PROPERTY(bool libraryOpen READ libraryOpen WRITE setLibraryOpen NOTIFY foldsChanged FINAL)
    Q_PROPERTY(bool playlistsOpen READ playlistsOpen WRITE setPlaylistsOpen NOTIFY foldsChanged FINAL)

public:
    struct Parts {
        Navigator& navigator;
        // Reads the playlists off the GUI thread.
        core::db::DatabaseReader& reader;
        core::CollectionActions& collections;
        core::TrackActions& actions;
        // Keeps what is folded between runs; may be missing.
        core::SettingsStore* settings = nullptr;
    };

    // The main views that come and go with where the music comes from.
    struct ShownViews {
        // The songs on this PC.
        bool songs = true;
        // The downloads. Without an account Library lists them, and the page
        // shows only where addons bring downloads.
        bool offline = true;
        bool podcasts = false;
        bool stations = false;

        friend bool operator==(const ShownViews&, const ShownViews&) = default;
    };

    // Library's page of the downloads, which has a route of its own.
    static constexpr QLatin1StringView DownloadsPage{"downloads"};
    // More playlists than this never reach the sidebar; Library lists them all.
    static constexpr int PlaylistLimit = 5;
    // How many of a playlist's first songs its sidebar cover is looked for in.
    static constexpr int CoverSongLimit = 40;

    // Everything in `parts` is owned by the composition root and outlives this.
    explicit SidebarViewModel(Parts parts, QObject* parent = nullptr);

    [[nodiscard]] SidebarNavListModel* navItems() { return &m_navItems; }
    [[nodiscard]] SidebarNavListModel* broadcastItems() { return &m_broadcastItems; }
    [[nodiscard]] SidebarPlaylistListModel* playlists() { return &m_playlists; }
    [[nodiscard]] SidebarNavListModel* libraryItems() { return &m_libraryItems; }
    [[nodiscard]] MenuItemListModel* libraryMenu() { return &m_libraryMenu; }
    [[nodiscard]] int activeKind() const { return m_active.kind; }
    [[nodiscard]] QString activePage() const { return m_active.page; }
    [[nodiscard]] bool activeInLibrary() const;
    [[nodiscard]] bool libraryOpen() const { return m_libraryOpen; }
    void setLibraryOpen(bool open);
    [[nodiscard]] bool playlistsOpen() const { return m_playlistsOpen; }
    void setPlaylistsOpen(bool open);

    void setShownViews(const ShownViews& shown);

    Q_INVOKABLE void openView(int kind);
    // One of libraryItems, by its page.
    Q_INVOKABLE void openLibraryPage(const QString& page);
    Q_INVOKABLE void openPlaylist(int row);
    // Liked Songs: the Favourites playlist.
    Q_INVOKABLE void openLiked();
    // "All playlists": Library's Playlists page.
    Q_INVOKABLE void openAllPlaylists();
    // Reads the playlists again, on the reader. The list keeps what it shows
    // until the answer comes; a request while a read is under way drops that
    // read's answer and reads once more when it ends.
    void refreshPlaylists();

signals:
    void activeChanged();
    void foldsChanged();

private:
    // A place in the sidebar: activeKind and activePage.
    struct Place {
        int kind = 0;
        QString page;

        friend bool operator==(const Place&, const Place&) = default;
    };

    [[nodiscard]] static std::optional<Place> placeOf(const Route& route);
    void showLibraryItems();
    void followNavigator();
    void startPlaylistsRead();
    void applyPlaylists(const SidebarPlaylistRead& read);

    Navigator& m_navigator;
    core::db::DatabaseReader& m_reader;
    core::TrackActions& m_actions;
    ShownViews m_shownViews;
    SidebarNavListModel m_navItems;
    SidebarNavListModel m_broadcastItems;
    SidebarNavListModel m_libraryItems;
    MenuItemListModel m_libraryMenu;
    SidebarPlaylistListModel m_playlists;
    core::SettingsStore* m_settings = nullptr;
    Place m_active;
    bool m_libraryOpen = true;
    bool m_playlistsOpen = true;
    // The newest playlists read; an answer of an older one is dropped.
    std::uint64_t m_playlistsGeneration = 0;
    bool m_playlistsReading = false;
    bool m_playlistsDirty = false;
};

} // namespace lmp::ui
