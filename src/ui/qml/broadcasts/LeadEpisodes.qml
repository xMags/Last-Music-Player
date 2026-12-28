pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// What to go on with (App.podcasts.leads): a large card, and up to two small ones
// beside it. While the new episodes are asked for, the places they may take are held.
Item {
    id: root

    property bool narrow: false

    readonly property EpisodeListModel episodes: App.podcasts.leads
    readonly property int gap: 14
    readonly property int places: App.podcasts.latestLoading ? 3 : episodes.count
    readonly property int sidePlaces: Math.max(0, places - 1)
    readonly property real leadWidth: sidePlaces > 0 ? (width - gap) * 1.62 / 2.62 : width
    readonly property real sideWidth: width - gap - leadWidth
    readonly property real sideHeight: (height - gap * (sidePlaces - 1)) / Math.max(1, sidePlaces)
    // Taller where large text needs it.
    property real leadHeight: 268

    signal menuRequested(int index, Item card, point at, bool fromKeyboard)

    function placeX(index: int, itemWidth: real): real {
        return Direction.place(index === 0 ? 0 : root.leadWidth + root.gap, itemWidth, root.width)
    }

    function placeY(index: int): real {
        return index < 2 ? 0 : (index - 1) * (root.sideHeight + root.gap)
    }

    height: places > 0 ? leadHeight : 0
    visible: places > 0

    SkeletonGroup {
        anchors.fill: parent
        visible: root.episodes.count < root.places
        loading: root.episodes.count === 0

        Repeater {
            model: root.places

            Skeleton {
                required property int index

                visible: index >= root.episodes.count
                x: root.placeX(index, width)
                y: root.placeY(index)
                width: index === 0 ? root.leadWidth : root.sideWidth
                height: index === 0 ? root.height : root.sideHeight
                radius: 20
            }
        }
    }

    Repeater {
        model: root.episodes

        Loader {
            id: place

            required property int index
            required property string title
            required property string podcast
            required property url artworkUrl
            required property string artworkId
            required property string timeText
            required property real progress
            required property bool started
            required property bool played
            required property bool current
            required property bool playing
            required property string remoteUrl

            readonly property bool isLead: index === 0

            x: root.placeX(index, width)
            y: root.placeY(index)
            width: isLead ? root.leadWidth : root.sideWidth
            height: isLead ? root.height : root.sideHeight
            sourceComponent: isLead ? leadCard : sideCard

            Component {
                id: leadCard

                LeadEpisodeCard {
                    id: lead

                    title: place.title
                    podcast: place.podcast
                    artworkUrl: place.artworkUrl
                    artworkId: place.artworkId
                    timeText: place.timeText
                    progress: place.progress
                    started: place.started
                    playing: place.playing
                    narrow: root.narrow
                    onPlayRequested: App.podcasts.toggleEpisode(root.episodes, place.index)
                    onPodcastRequested: App.podcasts.openPodcastOf(root.episodes, place.index)
                    onMenuRequested: (at, fromKeyboard) => root.menuRequested(place.index, lead, at, fromKeyboard)

                    Binding {
                        target: root
                        property: "leadHeight"
                        value: Math.max(268, lead.implicitHeight)
                        restoreMode: Binding.RestoreNone
                    }
                }
            }

            Component {
                id: sideCard

                SideEpisodeCard {
                    id: side

                    title: place.title
                    podcast: place.podcast
                    artworkUrl: place.artworkUrl
                    artworkId: place.artworkId
                    timeText: place.timeText
                    progress: place.progress
                    started: place.started
                    played: place.played
                    current: place.current
                    playing: place.playing
                    remoteUrl: place.remoteUrl
                    tall: root.sidePlaces === 1
                    onClicked: App.podcasts.toggleEpisode(root.episodes, place.index)
                    onMenuRequested: (at, fromKeyboard) => root.menuRequested(place.index, side, at, fromKeyboard)
                }
            }
        }
    }
}
