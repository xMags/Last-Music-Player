pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Rings that spread from the tuned radio while one of its stations plays, one after
// another.
Item {
    id: waves

    required property color color
    property bool running: false

    readonly property int ringCount: 3
    readonly property bool shown: waves.running && !Motion.reduced

    width: 340
    height: 340
    opacity: waves.shown ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        NumberAnimation { duration: Motion.radioColours; easing: Motion.ease }
    }

    AmbientPhase {
        id: clock

        running: waves.shown && waves.visible && Motion.windowShown
        held: Motion.ambientHeld
        period: Motion.radioWave
    }

    Repeater {
        model: waves.ringCount

        Rectangle {
            id: ring

            required property int index

            // Below 0 until its first turn comes.
            readonly property real age: clock.elapsed / Motion.radioWave - ring.index / waves.ringCount
            readonly property real progress: ring.age - Math.floor(ring.age)

            anchors.fill: parent
            visible: ring.age >= 0
            radius: width / 2
            color: "transparent"
            border.width: 2
            border.color: waves.color
            scale: 0.45 + 0.6 * ring.progress
            opacity: 0.5 * (1 - ring.progress)
        }
    }
}
