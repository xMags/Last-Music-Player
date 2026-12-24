import QtQuick
import QtQuick.Shapes

// A rounded frame in dashes, for a place that is still empty.
Shape {
    id: frame

    property real radius: 0
    property color color
    property color fill: "transparent"
    readonly property real lineWidth: 1

    preferredRendererType: Shape.CurveRenderer

    ShapePath {
        strokeWidth: frame.lineWidth
        strokeColor: frame.color
        strokeStyle: ShapePath.DashLine
        dashPattern: [4, 3]
        fillColor: frame.fill

        PathRectangle {
            x: frame.lineWidth / 2
            y: frame.lineWidth / 2
            width: frame.width - frame.lineWidth
            height: frame.height - frame.lineWidth
            radius: frame.radius
        }
    }
}
