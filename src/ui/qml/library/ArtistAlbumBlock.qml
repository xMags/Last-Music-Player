pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// One album of the artist on the Artists page: its cover, with its name and songs beside it,
// or below it where there is little room.
Grid {
    id: block

    required property int index
    required property string albumKey
    required property string title
    required property string info
    required property url artworkUrl
    required property string artworkId
    required property TrackListModel songs
    required property bool downloadable

    property bool narrow: false
    readonly property int coverSide: 172

    signal songActivated(int row)
    signal songLiked(int row)
    signal songMenuRequested(Item line, int row, point at, bool fromKeyboard)
    signal menuRequested(Item button)
    signal downloadRequested()

    columns: narrow ? 1 : 2
    columnSpacing: 26
    rowSpacing: 14

    Item {
        width: block.coverSide
        height: block.coverSide

        BoxShadow {
            anchors.fill: parent
            layers: Theme.shadowCard
            radius: 10
        }

        ArtTile {
            anchors.fill: parent
            radius: 10
            source: block.artworkUrl
            artworkId: block.artworkId
        }

        TapHandler {
            acceptedButtons: Qt.RightButton
            enabled: more.visible
            onTapped: block.menuRequested(more)
        }
    }

    Column {
        width: block.width - (block.narrow ? 0 : block.coverSide + block.columnSpacing)

        RowLayout {
            width: parent.width
            spacing: 8

            Column {
                Layout.fillWidth: true
                Layout.minimumWidth: 0

                AppText {
                    width: parent.width
                    text: block.title
                    font: Theme.emptyTitle
                    color: Theme.fg
                    elide: Text.ElideRight
                }

                AppText {
                    width: parent.width
                    text: Direction.parts(block.info)
                    font: Theme.collectionInfo
                    color: Theme.fgSecondary
                    elide: Text.ElideRight
                }
            }

            RoundAction {
                implicitWidth: 36
                implicitHeight: 36
                visible: block.downloadable && App.library.canDownload
                iconName: "download"
                toolTip: qsTr("Download")
                Accessible.name: qsTr("Download %1").arg(block.title)
                onClicked: block.downloadRequested()
            }

            RoundAction {
                id: more

                implicitWidth: 36
                implicitHeight: 36
                visible: block.albumKey !== ""
                iconName: "more"
                toolTip: qsTr("More options")
                Accessible.name: qsTr("More options for %1").arg(block.title)
                onClicked: block.menuRequested(more)
            }
        }

        Item { width: 1; height: 10 }

        Rectangle {
            width: parent.width
            height: 1
            color: Theme.divider
        }

        Repeater {
            model: block.songs

            SongLine {
                id: line

                required property int index

                width: parent.width
                numbered: true
                onClicked: block.songActivated(line.index)
                onLikeRequested: block.songLiked(line.index)
                onMenuRequested: (at, fromKeyboard) => block.songMenuRequested(line, line.index, at, fromKeyboard)
            }
        }
    }
}
