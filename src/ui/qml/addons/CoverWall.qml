pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import LastMusicPlayer

// Tilted rows of covers that fade into the card's colour toward its words,
// cut to the card's corners. A drawing stands in for each cover that is
// missing or still loading. The width is fixed and nothing moves, so the
// wall is drawn once and kept: resizing the window only moves the picture.
Item {
    id: wall

    property list<url> covers
    property bool quiet: false
    property color fill
    property real radius: 0

    readonly property bool mirrored: LayoutMirroring.enabled
    readonly property int tileCount: 24
    readonly property int tileColumns: 6
    readonly property int tileSpacing: 12
    readonly property int tilesWidth: 640
    readonly property real tileSide: (tilesWidth - (tileColumns - 1) * tileSpacing) / tileColumns

    implicitWidth: 556
    Accessible.ignored: true

    component WallTile: Item {
        id: tile

        required property int index
        readonly property int pixelSide: Math.ceil(wall.tileSide * Screen.devicePixelRatio)

        width: wall.tileSide
        height: wall.tileSide

        ArtPlaceholder {
            anchors.fill: parent
            visible: cover.opacity < 1
            artworkId: "cover wall " + tile.index
            radius: 12
            pixelSide: tile.pixelSide
        }

        Image {
            id: cover

            visible: false
            asynchronous: true
            opacity: status === Image.Ready ? 1 : 0
            sourceSize: Qt.size(tile.pixelSide, tile.pixelSide)
            source: wall.covers[tile.index] ?? ""

            Behavior on opacity {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.artCrossfade; easing: Motion.standard }
            }
        }

        CoverPicture {
            anchors.fill: parent
            picture: cover
            radius: 12
        }
    }

    RoundedClip {
        anchors.fill: parent
        radius: wall.radius

        Item {
            anchors.fill: parent
            layer.enabled: wall.quiet
            layer.effect: MultiEffect {
                saturation: -1
            }

            // The pictures need the screen's scale before they are made.
            Loader {
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.topMargin: -136
                anchors.rightMargin: -70
                width: wall.tilesWidth
                rotation: wall.mirrored ? 14 : -14
                active: wall.visible && Screen.devicePixelRatio > 0
                sourceComponent: Grid {
                    columns: wall.tileColumns
                    spacing: wall.tileSpacing

                    Repeater {
                        model: wall.tileCount

                        WallTile {}
                    }
                }
            }
        }

        Rectangle {
            anchors.fill: parent
            rotation: wall.mirrored ? 180 : 0
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: wall.fill }
                GradientStop { position: 0.27; color: Qt.alpha(wall.fill, 0.86) }
                GradientStop { position: 1; color: Qt.alpha(wall.fill, 0.18) }
            }
        }
    }
}
