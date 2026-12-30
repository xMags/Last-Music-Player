import QtQuick
import LastMusicPlayer

// A synced line in the side panel: the sung one stands in the full ink, the others quiet.
Item {
    id: line

    required property int index
    required property string modelData
    required property int textSize
    required property int padding
    required property int inset
    // How the line is said; empty when it is not shown.
    property string spoken: ""

    readonly property bool active: index === App.lyrics.activeLine
    // Solid: in a see-through one, joined letters show where they overlap.
    readonly property color quietInk: Qt.tint(Theme.frame, Qt.alpha(Theme.fg, 0.43))
    // Where the middle of the line comes to rest in this item.
    readonly property real focusMiddle: height / 2

    signal chosen()

    height: label.implicitHeight + (says.visible ? says.implicitHeight : 0) + line.padding

    AppText {
        id: label

        x: line.inset
        width: parent.width - 2 * x
        y: line.padding / 2
        text: line.modelData.length > 0 ? line.modelData : "…"
        wrapMode: Text.Wrap
        font.family: Theme.body.family
        font.pixelSize: line.textSize
        font.weight: Font.DemiBold
        // The same for every script: the fonts of some, such as Hindi, ask for too little.
        lineHeight: Math.round(line.textSize * 1.35)
        lineHeightMode: Text.FixedHeight
        color: line.active || hover.hovered ? Theme.fg : line.quietInk

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: 350; easing.type: Easing.InOutQuad }
        }
    }

    AppText {
        id: says

        x: line.inset
        anchors.top: label.bottom
        width: label.width
        visible: line.spoken !== ""
        text: line.spoken
        wrapMode: Text.Wrap
        font.family: Theme.body.family
        font.pixelSize: 15
        lineHeight: 21
        lineHeightMode: Text.FixedHeight
        color: label.color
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
