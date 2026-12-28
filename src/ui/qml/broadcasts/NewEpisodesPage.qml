pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Every new episode of the podcasts the listener follows.
Item {
    id: page

    readonly property int twoColumnsWidth: 720
    readonly property EpisodeListModel episodes: App.podcasts.allLatest

    BroadcastGrid {
        id: cards

        anchors.fill: parent
        minimumCardWidth: contentWidth >= page.twoColumnsWidth ? (contentWidth - columnGap) / 2 : contentWidth
        columnGap: 32
        rowGap: 0
        cardHeight: 77
        overflows: true
        pending: App.podcasts.latestLoading
        model: page.episodes

        header: PodcastListHead {
            width: cards.contentWidth
            title: qsTr("New episodes")
            emptyText: qsTr("No new episodes.")
            isEmpty: page.episodes.count === 0 && !App.podcasts.latestLoading

            EpisodeCardsSkeleton {
                width: parent.width
                visible: App.podcasts.latestLoading
                columns: cards.columns
                columnGap: cards.columnGap
            }
        }

        delegate: EpisodeCard {
            id: episode

            required property int index

            width: cards.cardWidth
            height: cards.cardHeight
            onClicked: App.podcasts.toggleEpisode(page.episodes, episode.index)
            onMenuRequested: (at, fromKeyboard) => {
                App.podcasts.prepareEpisodeMenu(page.episodes, episode.index)
                episodeMenus.open(episode, at.x, at.y, fromKeyboard)
            }
        }
    }

    TrackMenus {
        id: episodeMenus
    }
}
