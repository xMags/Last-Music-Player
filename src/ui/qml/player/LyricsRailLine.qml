import QtQuick
import LastMusicPlayer

// A synced line in the side panel: the sung one lights up and grows a little from its
// start, and the one after it comes up halfway.
Rectangle {
    id: line

    required property int index
    required property string modelData
    required property int textSize
    required property real lineSpacing
    required property int padding
    required property int inset

    readonly property bool active: index === App.lyrics.activeLine
    readonly property bool next: App.lyrics.activeLine >= 0 && index === App.lyrics.activeLine + 1
    readonly property real activeScale: 1.045

    signal chosen()

    height: label.implicitHeight + line.padding
    radius: 6
    color: hover.hovered ? Theme.hover : "transparent"

    AppText {
        id: label

        x: line.inset
        // Room for the sung line to grow.
        width: (parent.width - 2 * x) / line.activeScale
        anchors.verticalCenter: parent.verticalCenter
        text: line.modelData.length > 0 ? line.modelData : "…"
        wrapMode: Text.Wrap
        font.family: Theme.body.family
        font.pixelSize: line.textSize
        font.weight: line.active ? Font.DemiBold : Font.Normal
        lineHeight: line.lineSpacing
        color: line.active ? Theme.fg
            : line.next ? Theme.mixSrgb(Theme.fg, "transparent", 0.62) : Theme.fgTertiary
        transformOrigin: Direction.mirrored ? Item.Right : Item.Left
        scale: line.active && !Motion.reduced ? line.activeScale : 1
        // Enlarged from its outlines: the system's letter bitmaps smear when they
        // are stretched.
        renderType: label.scale !== 1 ? Text.CurveRendering : Text.NativeRendering

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: 350; easing.type: Easing.InOutQuad }
        }

        Behavior on scale {
            enabled: !Motion.reduced
            NumberAnimation { duration: 450; easing.type: Easing.Bezier; easing.bezierCurve: [0.22, 0.61, 0.36, 1, 1, 1] }
        }
    }

    HoverHandler {
        id: hover

        cursorShape: Qt.PointingHandCursor
    }

    TapHandler {
        onTapped: line.chosen()
    }

    Accessible.role: Accessible.Button
    Accessible.name: label.text
    Accessible.onPressAction: line.chosen()
}
