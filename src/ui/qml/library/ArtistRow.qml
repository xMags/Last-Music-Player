import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// An artist in the list of the Artists page: the photo and the name, tinted when chosen.
T.AbstractButton {
    id: row

    required property int index
    required property string key
    required property string title
    required property url artworkUrl
    required property string artworkId
    // One of the favourites.
    required property bool followed
    property bool chosen: false

    signal menuRequested(point at, bool fromKeyboard)

    implicitHeight: 54
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    text: title
    Accessible.name: title
    Accessible.description: followed ? qsTr("Favourite") : ""

    Keys.onMenuPressed: row.menuRequested(Qt.point(Direction.place(24, 0, width), height / 2), true)

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => row.menuRequested(eventPoint.position, false)
    }

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    contentItem: Item {
        ArtTile {
            id: photo

            x: Direction.place(10, width, row.width)
            anchors.verticalCenter: parent.verticalCenter
            width: 40
            height: 40
            radius: 20
            source: row.artworkUrl
            artworkId: row.artworkId !== "" ? row.artworkId : "artist:" + row.title
        }

        AppText {
            anchors.left: photo.right
            anchors.leftMargin: 12
            anchors.right: star.visible ? star.left : parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            text: row.title
            font: row.chosen ? Theme.navLabelActive : Theme.navLabel
            color: row.chosen ? Theme.accentColor : Theme.fg
            elide: Text.ElideRight
        }

        Icon {
            id: star

            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            visible: row.followed
            name: "star-fill"
            size: 14
            color: Theme.fgSecondary
        }
    }

    background: Rectangle {
        radius: Theme.radiusMd
        color: row.chosen ? Theme.accentSoft : "transparent"

        HoverTint {
            radius: parent.radius
            color: Theme.hover
            shown: row.hovered && !row.chosen
        }

        FocusRing {
            shown: row.visualFocus
            controlRadius: parent.radius
            offset: -2
        }
    }
}
