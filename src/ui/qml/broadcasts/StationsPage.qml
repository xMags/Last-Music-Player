pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Live radio (App.stations): the stage with the dial, a search by name and a country,
// the stations played last, then those of the tuned stop or by the name.
Item {
    id: page

    readonly property int recentOverlap: 32
    // The page starts at the window's top, under the title strip.
    readonly property int titleHeight: App.windowChrome.custom ? Theme.titleBarHeight : 0
    // 0 to 1 while the stations of a newly tuned stop come in.
    property real arrival: 1

    function openMenu(stations: TrackListModel, index: int, card: Item, at: point, fromKeyboard: bool) {
        App.stations.prepareMenu(stations, index)
        stationMenus.open(card, at.x, at.y, fromKeyboard)
    }

    Connections {
        target: App.stations

        function onTunedStationsChanged() {
            grid.keepPlace()
            if (!Motion.reduced)
                arrive.restart()
        }
    }

    NumberAnimation {
        id: arrive

        target: page
        property: "arrival"
        from: 0
        to: 1
        duration: Motion.radioArrive
        easing: Motion.standard
    }

    Binding {
        target: App.stations
        property: "columns"
        value: grid.columns
        restoreMode: Binding.RestoreNone
    }

    BroadcastGrid {
        id: grid

        anchors.fill: parent
        pending: App.stations.loading
        scrollLaneTopMargin: page.titleHeight
        model: App.stations.found
        onEndNeared: App.stations.showMore()

        header: Column {
            id: header

            readonly property bool hasRecent: App.stations.recent.count > 0

            width: grid.contentWidth
            bottomPadding: 16

            Item {
                width: parent.width
                height: stage.height + (recent.visible ? recent.height - page.recentOverlap : 0) + 26

                RadioStage {
                    id: stage

                    x: -grid.contentX
                    width: grid.width
                    hasRecent: header.hasRecent
                    settled: App.stations.ready
                    topInset: page.titleHeight
                }

                PageHeading {
                    id: heading

                    // Where the title and the search stand.
                    y: page.titleHeight + 16
                    title: qsTr("Live radio")
                    canPlay: App.stations.found.count > 0
                    playing: App.stations.onAir
                    onPlayClicked: App.stations.toggleTuned()
                    tools: StationBarTools {
                        onSearchRequested: {
                            heading.scrollToTop()
                            stage.focusSearch()
                        }
                    }
                }

                RecentStations {
                    id: recent

                    y: stage.height - page.recentOverlap
                    width: parent.width
                    visible: header.hasRecent && !stage.searching
                    onMenuRequested: (index, item, at, fromKeyboard) =>
                        page.openMenu(App.stations.recent, index, item, at, fromKeyboard)
                }
            }

            SkeletonGrid {
                width: parent.width
                visible: App.stations.ready && App.stations.loading
                rowCount: 3
            }

            EmptyState {
                width: parent.width
                visible: App.stations.error !== ""
                iconName: "radio"
                text: App.stations.error
                actionText: qsTr("Try again")
                onActionClicked: App.stations.refresh()
            }
        }

        delegate: Item {
            id: cell

            required property int index
            required property string title
            required property string artist
            required property url artworkUrl
            required property string artworkId
            required property bool playing
            required property bool liked
            required property bool unavailable
            required property string unavailableReason

            width: grid.cellWidth
            height: grid.cellHeight
            opacity: page.arrival

            StationTile {
                id: station

                anchors.left: parent.left
                y: 8 * (1 - page.arrival)
                width: grid.cardWidth
                title: cell.title
                artist: cell.artist
                artworkUrl: cell.artworkUrl
                artworkId: cell.artworkId
                playing: cell.playing
                saved: cell.liked
                unavailable: cell.unavailable
                unavailableReason: cell.unavailableReason
                onClicked: App.stations.play(App.stations.found, cell.index)
                onSaveToggled: App.stations.toggleSaved(cell.index)
                onMenuRequested: (at, fromKeyboard) =>
                    page.openMenu(App.stations.found, cell.index, station, at, fromKeyboard)
            }
        }
    }

    TrackMenus {
        id: stationMenus
    }
}
