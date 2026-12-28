import QtQuick
import QtQuick.Shapes
import LastMusicPlayer

// The tile behind a built-in addon's logo, which is drawn on 512 by 512 units.
// Grey while the addon is switched off or paused.
Item {
    id: tile

    property bool quiet: false
    property real size: 64
    required property color startColor
    required property color endColor

    default property alias drawing: shape.data

    readonly property int viewBoxSize: 512

    implicitWidth: size
    implicitHeight: size

    DiagonalGradient {
        anchors.fill: parent
        radius: AddonsStyle.logoRadius(tile.size)
        startColor: tile.quiet ? AddonsStyle.logoQuietStart : tile.startColor
        endColor: tile.quiet ? AddonsStyle.logoQuietEnd : tile.endColor
    }

    Shape {
        id: shape

        width: tile.viewBoxSize
        height: tile.viewBoxSize
        scale: tile.size / tile.viewBoxSize
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
    }
}
