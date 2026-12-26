pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Podcasts (App.podcasts): the episodes to go on with, then the shows people
// in the listener's country follow.
Item {
    id: page

    readonly property int minimumEpisodeWidth: 300
    readonly property int episodeSpacing: 12

    BroadcastGrid {
        id: shows

        anchors.fill: parent
        pending: App.podcasts.loading
        model: App.podcasts.popular

        header: Column {
            id: header

            readonly property int episodeColumns:
                Math.max(1, Math.floor((width + page.episodeSpacing) / (page.minimumEpisodeWidth + page.episodeSpacing)))

            width: shows.contentWidth
            bottomPadding: 16

            AppText {
                topPadding: 18
                bottomPadding: 22
                anchors.left: parent.left
                text: qsTr("Podcasts")
                font: Theme.viewTitle
                color: Theme.fg
                Accessible.role: Accessible.Heading
            }

            SectionHeader {
                width: parent.width
                visible: episodes.count > 0
                title: qsTr("Continue listening")
            }

            Item {
                width: 1
                height: 16
                visible: episodes.count > 0
            }

            Grid {
                width: parent.width
                columns: header.episodeColumns
                spacing: page.episodeSpacing
                bottomPadding: episodes.count > 0 ? 32 : 0

                Repeater {
                    id: episodes

                    model: App.podcasts.startedEpisodes

                    EpisodeCard {
                        id: episode

                        required property int index
                        required property var modelData

                        width: (header.width - page.episodeSpacing * (header.episodeColumns - 1)) / header.episodeColumns
                        title: modelData.title
                        podcast: modelData.podcast
                        artworkUrl: modelData.artworkUrl
                        artworkId: modelData.artworkId
                        progress: modelData.progress
                        leftText: modelData.leftText
                        playing: modelData.playing
                        onClicked: App.podcasts.playEpisode(episode.index)
                        onMenuRequested: (at, fromKeyboard) => {
                            App.podcasts.prepareEpisodeMenu(episode.index)
                            episodeMenus.open(episode, at.x, at.y, fromKeyboard)
                        }
                    }
                }
            }

            SectionHeader {
                width: parent.width
                visible: App.podcasts.ready && App.podcasts.error === ""
                title: qsTr("Popular")
            }

            Item {
                width: 1
                height: 16
                visible: App.podcasts.ready && App.podcasts.loading
            }

            SkeletonGrid {
                width: parent.width
                visible: App.podcasts.ready && App.podcasts.loading
                rowCount: 3
            }

            ErrorState {
                width: parent.width
                visible: App.podcasts.error !== ""
                text: App.podcasts.error
                onActionClicked: App.podcasts.refresh()
            }
        }

        delegate: Item {
            id: cell

            required property int index
            required property string title
            required property string subtitle
            required property url artworkUrl
            required property string artworkId

            width: shows.cellWidth
            height: shows.cellHeight

            Card {
                id: show

                anchors.left: parent.left
                width: shows.cardWidth
                title: cell.title
                subtitle: cell.subtitle
                artworkUrl: cell.artworkUrl
                artworkId: cell.artworkId
                hasMenu: false
                onClicked: App.podcasts.openPopular(cell.index)
            }
        }
    }

    TrackMenus {
        id: episodeMenus
    }
}
