import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A shortcut on Home: 64px high unless set otherwise, the cover at the left, the name beside it on
// silk in the cover's colour. It answers the pointer as every card does
// (CardFrame), as a whole and without the shadow. A click plays the collection; right click and
// the Menu key open its menu.
T.AbstractButton {
    id: tile

    required property int index
    required property string title
    required property url artworkUrl
    required property string artworkId
    // On show; the silk rests while it is not.
    property bool moving: true

    readonly property int radius: 8
    // Neighbours in one colour still fold differently.
    readonly property real seedStep: 1.37

    signal menuRequested(point at)

    implicitHeight: 64
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("Play %1").arg(title)

    Keys.onMenuPressed: tile.menuRequested(Qt.point(Direction.place(24, 0, width), height / 2))

    HoverHandler {
        id: pointer

        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => tile.menuRequested(eventPoint.position)
    }

    background: Item {
        transform: frame.rise

        CoverShades {
            id: cover

            source: tile.artworkUrl
        }


        FocusRing {
            shown: tile.visualFocus
        }
    }

    contentItem: Item {
        // The cover square runs to the tile's left edge: cut to its corners.
        // The title stays outside, as text in a clipping layer blurs.
        CardFrame {
            id: frame

            anchors.fill: parent
            hovered: tile.hovered
            pointerAt: pointer.point.position
            radius: tile.radius
            shadowed: false
            overflows: true
            // The cover grows in its place beside the title.
            zoomOrigin: Direction.mirrored ? Item.Right : Item.Left

            SilkPicture {
                anchors.fill: parent
                look: cover.silk
                seed: cover.silk.seed + tile.index * tile.seedStep
                moving: tile.moving
                radius: 0
                foot: 0
                folds: 1.8
            }

            Item {
                id: art

                anchors.left: parent.left
                width: height
                height: parent.height

                ArtTile {
                    anchors.fill: parent
                    radius: 0
                    source: tile.artworkUrl
                    artworkId: tile.artworkId
                }
            }
        }

        AppText {
            anchors.right: parent.right
            anchors.rightMargin: 14
            transform: frame.rise
            width: parent.width - art.width - 2 * 14
            anchors.verticalCenter: parent.verticalCenter
            text: tile.title
            font: Theme.quickTitle
            color: "white"
            elide: Text.ElideRight
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: tile.contentItem
    }
}
