import QtQuick
import QtQuick.Shapes

// A caption button's glyph (minimise, maximise, restore or close), drawn to
// match the system's own caption buttons pixel for pixel (measured at 100%
// and 125%): a box of 10 units rounded down to whole device pixels (12 px at
// 125%), placed on whole device pixels. Minimise is a crisp one-pixel bar.
// Maximise and restore are 1-unit outlines whose outer edges sit on pixel
// edges, with corners rounded 1.6 units. Close's diagonals run between the
// centres of the corner pixels, so both are equally sharp. The button must
// sit on whole device pixels itself (CaptionButton sizes it so).
Item {
    id: glyph

    // "minimize", "maximize", "restore" or "close".
    required property string kind
    property color color: "black"

    readonly property real dpr: Screen.devicePixelRatio > 0 ? Screen.devicePixelRatio : 1
    readonly property int sidePx: Math.floor(10 * dpr)
    readonly property int barPx: Math.max(1, Math.floor(dpr))
    // Restore: how far the square behind sits up and to the right.
    readonly property int offsetPx: Math.round(2 * dpr)
    readonly property int leftPx: Math.round((width * dpr - sidePx) / 2)
    readonly property int topPx: Math.round((height * dpr - sidePx) / 2)

    // In item units: the box, half the 1-unit outline, and the corner radius
    // of the outline's centre line (1.6 at its outer edge).
    readonly property real side: sidePx / dpr
    readonly property real offset: offsetPx / dpr
    readonly property real half: 0.5
    readonly property real radius: 1.1

    function px(devicePixels) {
        return devicePixels / dpr
    }

    Item {
        x: glyph.px(glyph.leftPx)
        y: glyph.px(glyph.topPx)
        width: glyph.side
        height: width

        // Minimise: a bar across the middle.
        Rectangle {
            visible: glyph.kind === "minimize"
            y: glyph.px(Math.floor((glyph.sidePx - glyph.barPx) / 2))
            width: parent.width
            height: glyph.px(glyph.barPx)
            color: glyph.color
            antialiasing: false
        }

        Shape {
            anchors.fill: parent
            visible: glyph.kind !== "minimize"
            preferredRendererType: Shape.CurveRenderer

            // Maximise: a rounded square.
            ShapePath {
                strokeColor: glyph.kind === "maximize" ? glyph.color : "transparent"
                strokeWidth: 1
                fillColor: "transparent"

                PathRectangle {
                    x: glyph.half
                    y: glyph.half
                    width: glyph.side - 2 * glyph.half
                    height: width
                    radius: glyph.radius
                }
            }

            // Restore: the front square, lower left.
            ShapePath {
                strokeColor: glyph.kind === "restore" ? glyph.color : "transparent"
                strokeWidth: 1
                fillColor: "transparent"

                PathRectangle {
                    x: glyph.half
                    y: glyph.offset + glyph.half
                    width: glyph.side - glyph.offset - 2 * glyph.half
                    height: width
                    radius: glyph.radius
                }
            }

            // Restore: the square behind, upper right, where the front one
            // does not cover it: a short left edge, the top, the right side
            // and a short bottom edge.
            ShapePath {
                strokeColor: glyph.kind === "restore" ? glyph.color : "transparent"
                strokeWidth: 1
                fillColor: "transparent"
                capStyle: ShapePath.FlatCap
                joinStyle: ShapePath.RoundJoin

                startX: glyph.offset + glyph.half
                startY: glyph.offset
                PathLine { x: glyph.offset + glyph.half; y: glyph.half + glyph.radius }
                PathArc {
                    x: glyph.offset + glyph.half + glyph.radius; y: glyph.half
                    radiusX: glyph.radius; radiusY: glyph.radius
                }
                PathLine { x: glyph.side - glyph.half - glyph.radius; y: glyph.half }
                PathArc {
                    x: glyph.side - glyph.half; y: glyph.half + glyph.radius
                    radiusX: glyph.radius; radiusY: glyph.radius
                }
                PathLine { x: glyph.side - glyph.half; y: glyph.side - glyph.offset - glyph.half - glyph.radius }
                PathArc {
                    x: glyph.side - glyph.half - glyph.radius; y: glyph.side - glyph.offset - glyph.half
                    radiusX: glyph.radius; radiusY: glyph.radius
                }
                PathLine { x: glyph.side - glyph.offset; y: glyph.side - glyph.offset - glyph.half }
            }

            // Close: two diagonals from corner pixel centre to corner pixel
            // centre, square-capped so the corner pixels fill as the
            // system's do. One path each, so both are drawn alike.
            ShapePath {
                strokeColor: glyph.kind === "close" ? glyph.color : "transparent"
                strokeWidth: 1
                fillColor: "transparent"
                capStyle: ShapePath.SquareCap

                startX: glyph.px(0.5); startY: glyph.px(0.5)
                PathLine { x: glyph.side - glyph.px(0.5); y: glyph.side - glyph.px(0.5) }
            }
            ShapePath {
                strokeColor: glyph.kind === "close" ? glyph.color : "transparent"
                strokeWidth: 1
                fillColor: "transparent"
                capStyle: ShapePath.SquareCap

                startX: glyph.side - glyph.px(0.5); startY: glyph.px(0.5)
                PathLine { x: glyph.px(0.5); y: glyph.side - glyph.px(0.5) }
            }
        }
    }
}
