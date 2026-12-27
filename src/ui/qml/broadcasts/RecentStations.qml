pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The stations played last (App.stations.recent), side by side in one box that lies
// over the lower edge of the stage. A narrow page shows the first two.
Rectangle {
    id: box

    signal menuRequested(int index, Item item, point at, bool fromKeyboard)

    readonly property int labelWidth: 96
    readonly property int shownCount: Math.min(App.stations.recent.count, width < 760 ? 2 : 4)
    readonly property real cellWidth: (width - box.labelWidth) / Math.max(1, box.shownCount)

    implicitHeight: 64
    radius: Theme.radiusXl
    color: Theme.surface
    border.width: 1
    border.color: Theme.stroke
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Recently played")

    BoxShadow {
        z: -1
        anchors.fill: parent
        layers: Theme.shadowCard
        radius: box.radius
    }

    AppText {
        anchors.left: parent.left
        anchors.leftMargin: 18
        anchors.verticalCenter: parent.verticalCenter
        width: box.labelWidth - 18
        text: qsTr("Recently played")
        font: Theme.sectionLink
        lineHeight: 16
        lineHeightMode: Text.FixedHeight
        color: Theme.fgSecondary
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }

    Repeater {
        model: App.stations.recent

        T.AbstractButton {
            id: station

            required property int index
            required property string title
            required property url artworkUrl
            required property string artworkId
            required property bool playing

            x: Direction.place(box.labelWidth + station.index * box.cellWidth, width, box.width)
            y: 1
            width: box.cellWidth
            height: box.height - 2
            visible: station.index < box.shownCount
            text: station.title
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            onClicked: App.stations.play(App.stations.recent, station.index)
            Keys.onMenuPressed: box.menuRequested(station.index, station, Qt.point(width / 2, height / 2), true)

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: eventPoint => box.menuRequested(station.index, station, eventPoint.position, false)
            }

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }

            background: ButtonSurface {
                anchors.fill: parent
                anchors.margins: 4
                radius: Theme.radiusLg - 2
                color: station.hovered ? Theme.hover : "transparent"
                border.width: 0
                focusShown: station.visualFocus
                focusOffset: 0
            }

            contentItem: Item {
                Rectangle {
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: 32
                    color: Theme.stroke
                }

                ArtTile {
                    id: art

                    anchors.left: parent.left
                    anchors.leftMargin: 14
                    anchors.verticalCenter: parent.verticalCenter
                    width: 40
                    height: 40
                    radius: Theme.radiusMd
                    source: station.artworkUrl
                    artworkId: station.artworkId
                }

                Rectangle {
                    anchors.fill: art
                    radius: art.radius
                    color: "transparent"
                    border.width: 1
                    border.color: Theme.stroke
                }

                AppText {
                    anchors.left: art.right
                    anchors.leftMargin: 10
                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: station.title
                    font: Theme.chipLabel
                    lineHeight: 17
                    lineHeightMode: Text.FixedHeight
                    color: station.playing ? Theme.accentColor : Theme.fg
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
        }
    }
}
