pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Live radio (App.stations): a search by name and a country at the top, the
// stations played last, then those of the country or by the name.
Item {
    id: page

    readonly property int controlHeight: 44
    // Below this the controls go under the title.
    readonly property int narrowWidth: 720

    function openMenu(stations: TrackListModel, index: int, card: Item, at: point, fromKeyboard: bool) {
        App.stations.prepareMenu(stations, index)
        stationMenus.open(card, at.x, at.y, fromKeyboard)
    }

    BroadcastGrid {
        id: grid

        anchors.fill: parent
        pending: App.stations.loading
        model: App.stations.found

        header: Column {
            id: header

            readonly property bool narrow: width < page.narrowWidth

            width: grid.contentWidth
            topPadding: 18
            bottomPadding: 16

            GridLayout {
                width: parent.width
                columns: header.narrow ? 1 : 2
                columnSpacing: 24
                rowSpacing: 16

                AppText {
                    Layout.fillWidth: true
                    text: qsTr("Live radio")
                    font: Theme.viewTitle
                    color: Theme.fg
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                }

                RowLayout {
                    Layout.fillWidth: header.narrow
                    spacing: 10

                    SearchField {
                        id: search

                        Layout.fillWidth: true
                        Layout.preferredWidth: 300
                        Layout.preferredHeight: page.controlHeight
                        placeholderText: qsTr("Search stations")
                        text: App.stations.name
                        onQueryCommitted: text => App.stations.find(text)
                        onSubmitted: text => App.stations.find(text)
                    }

                    CountryPicker {
                        id: picker

                        Layout.preferredHeight: page.controlHeight
                        listName: qsTr("Countries")
                        Accessible.name: qsTr("Country")
                        text: App.stations.countryName
                        choices: App.stations.countryChoices
                        searchText: App.stations.countrySearch
                        background: SettingsPickerBox { picker: picker }
                        onSearchEdited: text => App.stations.countrySearch = text
                        onChosen: code => App.stations.chooseCountry(code)
                    }
                }
            }

            Item { width: 1; height: 26 }

            Column {
                width: parent.width
                visible: App.stations.recent.count > 0 && App.stations.name === ""
                bottomPadding: 28

                Shelf {
                    id: recent

                    width: parent.width
                    title: qsTr("Recently played")
                    model: App.stations.recent

                    delegate: TrackTile {
                        id: recentCard

                        required property int index

                        width: recent.cardWidth
                        onClicked: App.stations.play(App.stations.recent, recentCard.index)
                        onMenuRequested: (at, fromKeyboard) =>
                            page.openMenu(App.stations.recent, recentCard.index, recentCard, at, fromKeyboard)
                    }
                }
            }

            SectionHeader {
                width: parent.width
                visible: App.stations.ready && App.stations.error === ""
                title: App.stations.heading
            }

            Item {
                width: 1
                height: 16
                visible: App.stations.ready && App.stations.loading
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
            required property bool unavailable
            required property string unavailableReason

            width: grid.cellWidth
            height: grid.cellHeight

            TrackTile {
                id: station

                anchors.left: parent.left
                width: grid.cardWidth
                title: cell.title
                artist: cell.artist
                artworkUrl: cell.artworkUrl
                artworkId: cell.artworkId
                playing: cell.playing
                unavailable: cell.unavailable
                unavailableReason: cell.unavailableReason
                // Nothing to download.
                remoteUrl: ""
                onClicked: App.stations.play(App.stations.found, cell.index)
                onMenuRequested: (at, fromKeyboard) =>
                    page.openMenu(App.stations.found, cell.index, station, at, fromKeyboard)
            }
        }
    }

    TrackMenus {
        id: stationMenus
    }
}
