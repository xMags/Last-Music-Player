import QtQuick
import QtQuick.Shapes
import LastMusicPlayer

// Melometa's logo: two leaves on a coloured tile, or on a grey one while
// Melometa is switched off or paused.
Item {
    id: logo

    property bool quiet: false
    property real size: 64

    readonly property real radius: size * 0.28
    readonly property int viewBoxSize: 512

    implicitWidth: size
    implicitHeight: size

    component Leaf: ShapePath {
        id: leaf

        required property string outline

        strokeColor: "transparent"

        PathSvg { path: leaf.outline }
    }

    DiagonalGradient {
        anchors.fill: parent
        radius: logo.radius
        startColor: logo.quiet ? AddonsStyle.logoQuietStart : AddonsStyle.logoStart
        endColor: logo.quiet ? AddonsStyle.logoQuietEnd : AddonsStyle.logoEnd
    }

    Shape {
        width: logo.viewBoxSize
        height: logo.viewBoxSize
        scale: logo.size / logo.viewBoxSize
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer

        Leaf {
            fillColor: "white"
            outline: "M247 404C132 380 78 272 96 112C204 158 258 262 247 404Z"
        }

        Leaf {
            fillColor: Qt.rgba(1, 1, 1, 0.72)
            outline: "M265 404C380 380 434 272 416 112C308 158 254 262 265 404Z"
        }
    }
}
