pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A country: the faces of the artists who lead there, its name and theirs.
T.AbstractButton {
    id: card

    required property string name
    required property string artists
    required property list<string> faces

    readonly property int faceSize: 40
    readonly property int faceOverlap: 12

    implicitHeight: 2 * padding + faceSize + 12 + nameText.height + artistsText.height
    padding: 16
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("%1, %2").arg(card.name).arg(card.artists)

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: 14
        color: card.hovered ? Theme.neutral : Theme.surface
        border.width: 1
        border.color: Theme.stroke

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.menuItemFade; easing: Motion.linear }
        }

        FocusRing {
            shown: card.visualFocus
        }
    }

    contentItem: Item {
        Row {
            anchors.left: parent.left
            spacing: -card.faceOverlap

            Repeater {
                model: card.faces

                // The ring parts a face from the one it overlaps.
                Rectangle {
                    id: face

                    required property string modelData

                    width: card.faceSize
                    height: card.faceSize
                    radius: width / 2
                    color: Theme.surface

                    ArtTile {
                        anchors.fill: parent
                        anchors.margins: 2
                        radius: width / 2
                        artworkId: face.modelData
                    }
                }
            }
        }

        AppText {
            id: nameText

            y: card.faceSize + 12
            width: parent.width
            text: card.name
            font: Theme.searchTopTitle
            lineHeight: 22
            lineHeightMode: Text.FixedHeight
            color: Theme.fg
            elide: Text.ElideRight
        }

        AppText {
            id: artistsText

            anchors.top: nameText.bottom
            width: parent.width
            text: card.artists
            font: Theme.cardSubtitle
            lineHeight: Theme.lineHeightCardSubtitle
            lineHeightMode: Text.FixedHeight
            color: Theme.fgSecondary
            elide: Text.ElideRight
        }
    }
}
