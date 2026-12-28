pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The popular podcasts of one topic (App.podcastTopic).
Item {
    id: page

    readonly property PodcastTopicViewModel model: App.podcastTopic

    Connections {
        target: page.model

        function onArrived() {
            shows.keepPlace()
            arrival.begin()
        }
    }

    BroadcastArrival {
        id: arrival
    }

    BroadcastGrid {
        id: shows

        anchors.fill: parent
        minimumCardWidth: 148
        columnGap: 16
        rowGap: 22
        pending: page.model.loading
        model: page.model.podcasts

        header: Column {
            width: shows.contentWidth
            topPadding: 16
            spacing: 18

            BackLink {
                id: back

                anchors.left: parent.left
                onClicked: App.navigator.back()
            }

            TopicBand {
                width: parent.width
                title: page.model.title
                tileObject: page.model.tileObject
                tileColor: page.model.tileColor

                PageHeading {
                    anchors.bottom: parent.bottom
                    backLink: back
                    title: page.model.title
                    onBackClicked: App.navigator.back()
                }
            }

            // With the column's own spacing, the cards stand a little further off.
            Item {
                width: 1
                height: 6
            }

            SkeletonGrid {
                width: parent.width
                visible: page.model.loading
                minimumCardWidth: shows.minimumCardWidth
                columnGap: shows.columnGap
                rowGap: shows.rowGap
                rowCount: 3
            }

            EmptyState {
                width: parent.width
                visible: page.model.error !== ""
                iconName: "nav-podcasts"
                text: page.model.error
                actionText: page.model.canRetry ? qsTr("Try again") : ""
                onActionClicked: page.model.refresh()
            }
        }

        delegate: PodcastCell {
            id: show

            grid: shows
            opacity: arrival.progress
            rise: arrival.rise
            onClicked: App.podcasts.openPodcast(page.model.podcasts, index)
            onMenuRequested: (at, fromKeyboard) =>
                podcastMenus.open(page.model.podcasts, index, show, at, fromKeyboard)
        }
    }

    PodcastMenus {
        id: podcastMenus
    }
}
