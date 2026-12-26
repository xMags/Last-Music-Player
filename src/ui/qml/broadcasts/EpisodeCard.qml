import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// An episode that was stopped before its end: its cover, title and podcast,
// how much is left and how far it got. A click goes on with it; right click
// and the Menu key open its menu.
T.AbstractButton {
    id: card

    required property string title
    required property string podcast
    required property url artworkUrl
    required property string artworkId
    required property real progress
    required property string leftText
    required property bool playing

    readonly property int coverSize: 64

    signal menuRequested(point at, bool fromKeyboard)

    implicitHeight: coverSize + 2 * 12
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("Play %1").arg(title)
    Accessible.description: [podcast, leftText].filter(part => part !== "").join(", ")

    Keys.onMenuPressed: card.menuRequested(Qt.point(width / 2, height / 2), true)

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => card.menuRequested(eventPoint.position, false)
    }

    background: Rectangle {
        radius: Theme.radiusLg
        color: card.hovered ? Theme.rowHover : Theme.surface
        border.width: 1
        border.color: Theme.stroke

        FocusRing {
            shown: card.visualFocus
            controlRadius: Theme.radiusLg
        }
    }

    contentItem: Item {
        ArtTile {
            id: cover

            x: Direction.place(12, width, card.width)
            anchors.verticalCenter: parent.verticalCenter
            width: card.coverSize
            height: card.coverSize
            radius: Theme.radiusMd
            source: card.artworkUrl
            artworkId: card.artworkId
        }

        Column {
            x: Direction.place(12 + card.coverSize + 14, width, card.width)
            anchors.verticalCenter: parent.verticalCenter
            width: card.width - card.coverSize - 12 - 14 - 14
            spacing: 3

            AppText {
                width: parent.width
                text: card.title
                font: Theme.trackTitle
                color: card.playing ? Theme.accentColor : Theme.fg
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                text: [card.podcast, card.leftText].filter(part => part !== "").join(" · ")
                font: Theme.trackArtist
                color: Theme.fgSecondary
                elide: Text.ElideRight
            }

            Item { width: 1; height: 3 }

            Rectangle {
                width: parent.width
                height: 4
                radius: 2
                color: Theme.neutral

                Rectangle {
                    anchors.left: parent.left
                    width: Math.max(height, parent.width * Math.min(1, card.progress))
                    height: parent.height
                    radius: parent.radius
                    color: Theme.accentColor
                }
            }
        }
    }
}
