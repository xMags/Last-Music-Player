import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A mood, genre, decade or podcast topic: a 104px tile with its name (two lines at most) and,
// at the end, an object in its own glow. A narrow tile has a smaller object
// under the name. It answers the pointer as every card does (CardFrame).
T.AbstractButton {
    id: tile

    required property string title
    required property string tileObject
    required property color tileColor

    readonly property bool narrow: width < 236
    readonly property int nameMargin: 16
    readonly property int nameWidth: width - 2 * nameMargin - (narrow ? 0 : 96)

    implicitHeight: 104
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("Browse %1").arg(title)

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
    }

    background: Item {
        CardFrame {
            anchors.fill: parent
            hovered: tile.hovered
            pointerAt: pointer.point.position
            radius: 16
            shadowAtRest: false

            Rectangle {
                anchors.fill: parent
                radius: 16
                color: tile.tileColor
            }

            CoverPicture {
                id: end

                anchors.right: parent.right
                // As far as the glow reaches.
                width: tile.narrow ? 130 : 210
                height: parent.height
                radius: 16
                picture: drawing
                transform: Scale {
                    origin.x: end.width / 2
                    xScale: Direction.mirrored ? -1 : 1
                }
            }

            Image {
                id: drawing

                readonly property real ratio: Screen.devicePixelRatio

                visible: false
                asynchronous: true
                retainWhileLoading: true
                sourceSize: Qt.size(Math.ceil(end.width * ratio), Math.ceil(end.height * ratio))
                source: ratio > 0 && tile.width > 0
                    ? "image://placeholder/" + (tile.narrow ? "narrow-tiles/" : "tiles/") + tile.tileObject : ""
            }
        }

        FocusRing {
            shown: tile.visualFocus
        }
    }

    contentItem: Item {
        AppText {
            anchors.left: parent.left
            anchors.leftMargin: tile.nameMargin
            y: tile.narrow ? tile.nameMargin : Math.max(tile.nameMargin, (parent.height - height) / 2)
            width: tile.nameWidth
            text: tile.title
            font: Theme.searchCategory
            lineHeight: Theme.lineHeightSearchCategory
            lineHeightMode: Text.FixedHeight
            color: "white"
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: tile.contentItem
    }
}
