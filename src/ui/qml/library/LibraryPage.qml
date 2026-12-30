pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The Library (App.library): the page the sidebar opened, below the bar with its name
// (LibraryBar). Each page is a file of its own and scrolls itself, so long lists stay smooth.
// An empty library offers to choose a music folder.
RetainedPage {
    id: page

    readonly property Component shownPage: {
        if (App.library.empty)
            return emptyLibrary
        switch (App.library.tab) {
        case "artists": return artists
        case "albums": return albums
        case "songs": return songs
        case "history": return history
        case "playlists": return playlists
        default: return recentlyAdded
        }
    }

    // What scrolls on the page on show.
    readonly property Flickable currentView: (shown.item as LibraryPart)?.view ?? null

    ScrollMemory {
        retainedPage: page
        target: page.currentView
    }

    Loader {
        id: shown

        anchors.fill: parent
        anchors.topMargin: Theme.pageBarHeight
        sourceComponent: page.shownPage
    }

    Component {
        id: recentlyAdded

        RecentlyAddedPage {}
    }

    Component {
        id: artists

        ArtistsPage {
            current: page.current
        }
    }

    Component {
        id: albums

        AlbumsPage {}
    }

    Component {
        id: songs

        SongsPage {}
    }

    Component {
        id: history

        HistoryPage {}
    }

    Component {
        id: playlists

        PlaylistsPage {
            moving: page.current
        }
    }

    Component {
        id: emptyLibrary

        Item {
            EmptyState {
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
