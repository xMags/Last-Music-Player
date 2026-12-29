import QtQuick
import LastMusicPlayer

// A soft light that glides along a thin bar from left to right while something is waited
// for. A short wait shows nothing, so a song that starts at once does not flicker. Fill
// the bar with it. Reduced motion lights the whole bar instead.
Item {
    id: light

    required property bool running
    property color color: Theme.accentColor

    readonly property int patienceMs: 350
    readonly property int passMs: 1500
    readonly property int fadeMs: 220
    // How much of the bar the light covers.
    readonly property real reach: 0.4
    // It lasted long enough to show.
    readonly property bool shown: light.running && patience.elapsed

    clip: true
    opacity: light.shown ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: light.fadeMs; easing: Motion.ease }
    }

    Timer {
        id: patience

        property bool elapsed: false

        interval: light.patienceMs
        running: light.running
        onRunningChanged: {
            if (running)
                elapsed = false
        }
        onTriggered: elapsed = true
    }

    AmbientPhase {
        id: pass

        running: light.visible && !Motion.reduced && Motion.windowShown
        period: light.passMs
    }

    Rectangle {
        readonly property real travel: 0.5 - 0.5 * Math.cos(Math.PI * pass.phase)

        visible: !Motion.reduced
        x: -width + travel * (light.width + width)
        width: light.width * light.reach
        height: light.height
        radius: height / 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.alpha(light.color, 0) }
            GradientStop { position: 0.6; color: light.color }
            GradientStop { position: 1; color: Qt.alpha(light.color, 0) }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: Motion.reduced
        radius: height / 2
        color: Qt.alpha(light.color, 0.45)
    }
}
