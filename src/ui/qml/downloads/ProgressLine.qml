import QtQuick
import LastMusicPlayer

// .offline-progress: a 4px bar on the strong stroke, the fill in the
// accent; with the size unknown a 35% stretch sweeps across (1.4s), or,
// under reduced motion, a full faint bar.
Rectangle {
    id: line

    property int percent: 0
    property bool indeterminate: false
    property color fillColor: Theme.accentColor

    // Fills from the reading direction's start.
    transform: Scale {
        origin.x: line.width / 2
        xScale: Direction.mirrored ? -1 : 1
    }

    implicitHeight: 4
    height: 4
    radius: 2
    color: Theme.strokeStrong
    clip: true

    Rectangle {
        id: bar

        height: parent.height
        radius: 2
        color: line.fillColor
        opacity: line.indeterminate && Motion.reduced ? 0.45 : 1
        width: line.indeterminate ? (Motion.reduced ? line.width : line.width * 0.35)
                                  : line.width * Math.max(0, Math.min(100, line.percent)) / 100
        x: 0

        Behavior on width {
            enabled: !Motion.reduced && !line.indeterminate
            NumberAnimation { duration: 240 }
        }

        NumberAnimation on x {
            running: line.indeterminate && !Motion.reduced && line.visible && !Motion.ambientHeld
            from: -line.width * 0.35
            to: line.width
            duration: 1400
            easing.type: Easing.InOutQuad
            loops: Animation.Infinite
            onStopped: bar.x = 0
        }
    }
}
