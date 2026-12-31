pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The chosen artist (App.libraryArtist): the name with what can be done, then each album with
// its songs.
Item {
    id: pane

    readonly property LibraryArtistViewModel artist: App.libraryArtist
    readonly property bool hasSongs: artist.songCount > 0
    // The covers stand over their songs.
    readonly property bool narrow: list.width < 480

    // As on the page around it (LibraryPart).
    property int topInset: 0
    property int marginUnderBar: 0

    // The artist's own page was asked for.
    signal pageRequested()
    signal menuRequested(Item button)

    ListView {
        id: list

        x: Direction.place(28, width, pane.width)
        width: pane.width - 28 - 34
        height: pane.height
        displayMarginBeginning: pane.marginUnderBar
        boundsBehavior: Flickable.StopAtBounds
        spacing: 36
        bottomMargin: 60
        cacheBuffer: 1200
        model: pane.artist.albums

        header: Column {
            width: list.width
            // The first albums arrive after the header has its height: it stays in view.
            onHeightChanged: {
                if (list.contentY - list.originY < 40)
                    Qt.callLater(list.positionViewAtBeginning)
            }
            topPadding: pane.topInset + 24
            bottomPadding: 26

            RowLayout {
                width: parent.width
                spacing: 8

                Column {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0

                    AppText {
                        width: parent.width
                        text: pane.artist.name
                        font: Theme.paneTitle
                        color: Theme.fg
                        elide: Text.ElideRight
                    }

                    AppText {
                        width: parent.width
                        visible: text !== ""
                        text: Direction.parts(pane.artist.info)
                        font: Theme.collectionInfo
                        color: Theme.fgSecondary
                        elide: Text.ElideRight
                    }
                }

                PaneAction {
                    visible: pane.hasSongs
                    iconName: "play"
                    toolTip: qsTr("Play")
                    onClicked: pane.artist.play()
                }

                PaneAction {
                    visible: pane.hasSongs
                    iconName: "shuffle"
                    toolTip: qsTr("Shuffle")
                    onClicked: pane.artist.shuffle()
                }

                PaneAction {
                    visible: pane.artist.canFollow
                    enabled: !pane.artist.followBusy
                    iconName: pane.artist.followed ? "star-fill" : "star"
                    toolTip: pane.artist.followed ? qsTr("Remove from favourites") : qsTr("Add to favourites")
                    onClicked: pane.artist.toggleFollow()
                }

                PaneAction {
                    id: more

                    iconName: "more"
                    toolTip: qsTr("More options")
                    onClicked: pane.menuRequested(more)
                }
            }

            Item { width: 1; height: 14 }

            Rectangle {
                width: parent.width
                height: 1
                color: Theme.stroke
            }

            // An artist followed without any saved songs.
            Column {
                width: parent.width
                visible: !pane.hasSongs
                topPadding: 26
                spacing: 16

                AppText {
                    width: parent.width
                    text: qsTr("None of this artist's songs are in your library yet.")
                    font: Theme.viewSubtitle
                    color: Theme.fgSecondary
                    wrapMode: Text.Wrap
                }

                AppButton {
                    anchors.left: parent.left
                    text: qsTr("View artist")
                    onClicked: pane.pageRequested()
                }
            }
        }

        delegate: ArtistAlbumBlock {
            id: block

            width: list.width
            narrow: pane.narrow
            onSongActivated: row => pane.artist.playSong(block.index, row)
            onSongLiked: row => pane.artist.likeSong(block.index, row)
            onSongMenuRequested: (line, row, at, fromKeyboard) => {
                pane.artist.prepareSongMenu(block.index, row)
                songMenus.open(line, at.x, at.y, fromKeyboard)
            }
            onMenuRequested: button => albumMenu.openFor(button, Qt.point(0, button.height + 4), false, "album",
                                                         block.albumKey, block.title)
            onDownloadRequested: {
                App.library.prepareCollectionMenu("album", block.albumKey, block.title)
                App.library.triggerCardMenu("download")
            }
        }

        AppScrollBar.vertical: AppScrollBar {
            parent: pane
            x: Direction.place(pane.width - width, width, pane.width)
            height: pane.height
            laneTopMargin: pane.topInset
            visible: size < 1
        }

        WheelScroll { flickable: list }
    }

    Connections {
        target: pane.artist

        // Another artist starts at the top.
        function onChosen() {
            list.positionViewAtBeginning()
        }
    }

    component PaneAction: RoundAction {
        implicitWidth: 36
        implicitHeight: 36
        Accessible.name: toolTip
    }

    LibraryCardMenu {
        id: albumMenu

        parent: pane
    }

    TrackMenus {
        id: songMenus
    }
}
