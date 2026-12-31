pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The Library (App.library): the page the sidebar opened, below the bar with its name
// (LibraryBar). Each page is a file of its own and scrolls itself, so long lists stay smooth.
// An empty library offers to choose a music folder.
RetainedPage {
    id: page

    readonly property LibraryTab shownTab: [recentlyAdded, artists, albums, songs, playlists].find(place => place.shown)
        ?? null

    // What scrolls on the page on show.
    readonly property Flickable currentView: (shownTab?.item as LibraryPart)?.view ?? null

    ScrollMemory {
        retainedPage: page
        target: page.currentView
    }

    LibraryTab {
        id: recentlyAdded

        tab: "recent"
        sourceComponent: RecentlyAddedPage {}
    }

    LibraryTab {
        id: artists

        tab: "artists"
        sourceComponent: ArtistsPage {
            current: page.current && artists.shown
        }
    }

    LibraryTab {
        id: albums

        tab: "albums"
        sourceComponent: AlbumsPage {}
    }

    LibraryTab {
        id: songs

        tab: "songs"
        sourceComponent: SongsPage {}
    }

    LibraryTab {
        id: playlists

        tab: "playlists"
        sourceComponent: PlaylistsPage {
            moving: page.current && playlists.shown
        }
    }

    Loader {
        anchors.fill: parent
        active: App.library.empty

        sourceComponent: Item {
            EmptyState {
                y: Theme.pageBarHeight
                width: parent.width
                iconName: "music-note"
                title: qsTr("Your library is empty")
                text: qsTr("Choose the folder your music is in, and it will appear here.")
                actionText: qsTr("Choose music folder")
                onActionClicked: App.librarySettings.changeFolder()
            }
        }
    }
}
