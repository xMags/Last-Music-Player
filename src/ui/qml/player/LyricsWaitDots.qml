pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Three dots in place of a line while nobody sings. They light one after another, the
// last one as the singing begins, and breathe slowly.
Row {
    id: dots

    required property int textSize
    required property bool running

    readonly property real breathMs: 4000
    readonly property real fullSwell: 1.35
    readonly property real dimmest: 0.4

    // How much of the wait is over, 0 to 1.
    property real share: 0
    property real swell: 1

    function follow(): void {
        dots.share = App.lyrics.waitShare()
        // At its smallest when the singing begins.
        const breath = 0.5 - 0.5 * Math.cos(App.lyrics.waitLeftMs() / dots.breathMs * 2 * Math.PI)
        dots.swell = Motion.reduced ? 1 : 1 + (dots.fullSwell - 1) * breath
    }

    spacing: Math.round(dots.textSize * 0.3)
    scale: dots.swell
    transformOrigin: Direction.mirrored ? Item.Right : Item.Left

    onRunningChanged: dots.follow()
    Component.onCompleted: dots.follow()

    FrameAnimation {
        running: dots.running && App.playerBar.playing && Motion.windowShown
        onTriggered: dots.follow()
    }

    Connections {
        target: App.lyrics
        enabled: dots.running

        function onPositionReported(): void {
            dots.follow()
        }
    }

    Repeater {
        model: 3

        Rectangle {
            required property int index

            width: Math.round(dots.textSize * 0.28)
            height: width
            radius: width / 2
            color: "#ffffff"
            opacity: dots.dimmest + (1 - dots.dimmest) * Math.max(0, Math.min(1, dots.share * 3 - index))
        }
    }
}
