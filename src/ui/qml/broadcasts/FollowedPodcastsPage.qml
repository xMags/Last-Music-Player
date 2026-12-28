pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every podcast the listener follows.
Item {
    BroadcastGrid {
        id: shows

        anchors.fill: parent
        minimumCardWidth: 148
        columnGap: 16
        rowGap: 22
        model: App.podcasts.allFollowed

        header: PodcastListHead {
            width: shows.contentWidth
            title: qsTr("Your shows")
            emptyText: qsTr("You don't follow any shows yet.")
            isEmpty: App.podcasts.allFollowed.count === 0
        }

        delegate: PodcastCell {
            id: show

            grid: shows
            onClicked: App.podcasts.openPodcast(App.podcasts.allFollowed, index)
            onMenuRequested: (at, fromKeyboard) =>
                podcastMenus.open(App.podcasts.allFollowed, index, show, at, fromKeyboard)
        }
    }

    PodcastMenus {
        id: podcastMenus
    }
}
