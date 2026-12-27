pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import LastMusicPlayer

// What a cover shows when there is no picture: `standIn`, or else a drawing
// chosen from `artworkId`. `plain` shows one of the artwork gradients instead, in the hue
// the drawing would have.
Item {
    id: root

    property string artworkId
    property url standIn
    // Draws an artist's portrait instead of a cover design.
    property bool person: false
    property bool plain: false
    property real radius: 0
    // The item's longer side in screen pixels. Must be known before the item
    // is made: an image without a size loads at the wrong one first.
    required property int pixelSide

    readonly property bool ready: root.plain || drawing.status === Image.Ready

    // Square, like the drawings; CoverPicture crops it on other shapes.
    Image {
        id: drawing

        objectName: "placeholderDrawing"
        visible: false
        asynchronous: true
        // Resizing the window keeps the drawing up while the new size loads.
        retainWhileLoading: true
        sourceSize: Qt.size(root.pixelSide, root.pixelSide)
        source: root.plain ? "" : root.standIn.toString() !== "" ? root.standIn
            : Theme.placeholderArt(root.artworkId, root.person)
    }

    CoverPicture {
        anchors.fill: parent
        picture: drawing
        radius: root.radius
    }

    Loader {
        anchors.fill: parent
        active: root.plain
        sourceComponent: Item {
            Item {
                anchors.fill: parent
                layer.enabled: true
                // The mask's anti-aliased edge decides coverage: half coverage
                // is the edge, spread over the full soft band. With the defaults
                // every partly covered pixel counted as inside, so the corners
                // stair-stepped.
                layer.effect: MultiEffect {
                    maskEnabled: true
                    maskSource: mask
                    maskThresholdMin: 0.5
                    maskSpreadAtMin: 1.0
                }

                // linear-gradient(135deg, a, b): corner to corner on a square.
                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer

                    ShapePath {
                        strokeColor: "transparent"
                        fillGradient: LinearGradient {
                            x1: root.width / 2 - (root.width + root.height) / 4
                            y1: root.height / 2 - (root.width + root.height) / 4
                            x2: root.width / 2 + (root.width + root.height) / 4
                            y2: root.height / 2 + (root.width + root.height) / 4
                            GradientStop { position: 0; color: Theme.artworkGradientStart(root.artworkId) }
                            GradientStop { position: 1; color: Theme.artworkGradientEnd(root.artworkId) }
                        }
                        PathRectangle { width: root.width; height: root.height }
                    }
                }

                // The sheen: lighter at the top, a touch darker at the bottom.
                Rectangle {
                    anchors.fill: parent
                    gradient: Gradient {
                        GradientStop { position: 0; color: Theme.artSheenTop }
                        GradientStop { position: 0.35; color: "transparent" }
                        GradientStop { position: 1; color: Theme.artSheenBottom }
                    }
                }
            }

            Rectangle {
                id: mask

                anchors.fill: parent
                radius: root.radius
                visible: false
                layer.enabled: true
            }
        }
    }
}
