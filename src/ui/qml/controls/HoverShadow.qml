pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A shadow that deepens as its owner is lifted: the one at rest gives way to the other.
// The deeper one is made the first time it is needed, and kept.
Item {
    id: root

    property bool lifted: false
    property bool shownAtRest: true
    property var restLayers: Theme.shadowCard
    property var liftedLayers: Theme.shadowCardHover
    property real radius: 0
    // 0 at rest, 1 lifted.
    property real rise: lifted ? 1 : 0

    onLiftedChanged: {
        if (root.lifted)
            deeper.active = true
    }

    Behavior on rise {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.hoverLift; easing: Motion.ease }
    }

    BoxShadow {
        anchors.fill: parent
        visible: root.shownAtRest && root.rise < 1
        opacity: 1 - root.rise
        layers: root.restLayers
        radius: root.radius
    }

    Loader {
        id: deeper

        anchors.fill: parent
        active: false
        visible: root.rise > 0
        opacity: root.rise

        sourceComponent: BoxShadow {
            layers: root.liftedLayers
            radius: root.radius
        }
    }
}
