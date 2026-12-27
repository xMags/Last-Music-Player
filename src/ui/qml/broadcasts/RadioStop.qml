import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// One radio of the dial: large in the middle, smaller and with its name under it the
// farther out it stands.
T.AbstractButton {
    id: stop

    required property string name
    required property url picture
    required property color edge
    required property color middle
    required property color ink
    // From the middle of the dial, in stops.
    required property real distance

    readonly property bool tuned: stop.distance < 0.5
    readonly property int pictureSide: 196
    // Beyond these the Tab key passes a stop by, and it fades out.
    readonly property real reachable: 2.5
    readonly property real visibleTo: 3.9

    // Comes in once the stations are known.
    property real arrival: Motion.reduced ? 1 : 0

    width: 176
    height: 246
    opacity: stop.arrival * (1 - Math.min(stop.distance, 3) * 0.1)
        * Math.max(0, Math.min(1, (stop.visibleTo - stop.distance) / 0.8))
    visible: opacity > 0
    text: stop.name
    hoverEnabled: true
    focusPolicy: stop.tuned || stop.distance > stop.reachable ? Qt.NoFocus : Qt.StrongFocus

    Component.onCompleted: {
        if (!Motion.reduced)
            enter.start()
    }

    NumberAnimation {
        id: enter

        target: stop
        property: "arrival"
        to: 1
        duration: Motion.radioColours
        easing: Motion.ease
    }

    HoverHandler {
        enabled: !stop.tuned
        cursorShape: Qt.PointingHandCursor
    }

    Image {
        x: (stop.width - width) / 2
        width: stop.pictureSide
        height: stop.pictureSide
        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(height * Screen.devicePixelRatio))
        source: stop.picture
        asynchronous: true
        mipmap: true
        transformOrigin: Item.Bottom
        scale: Math.max(0.5, 1 - Math.min(stop.distance, 1) * 0.42 - Math.max(stop.distance - 1, 0) * 0.06)
            * (stop.hovered && !stop.tuned && !Motion.reduced ? 1.03 : 1)
    }

    AppText {
        y: 214
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: stop.name
        font: Theme.chipLabel
        color: stop.ink
        elide: Text.ElideRight
        opacity: stop.tuned ? 0 : 1

        Behavior on opacity {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.radioDialFade; easing: Motion.ease }
        }
    }

    FocusRing {
        shown: stop.visualFocus
        controlRadius: Theme.radius2xl
        border.color: stop.ink
    }
}
