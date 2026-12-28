import QtQuick
import LastMusicPlayer

// The ground of an episode's card: two shades of its cover, which come in once the
// cover has been seen. `ink` is easy to read on both.
Item {
    id: ground

    property alias cover: shades.source
    property alias glowCentre: light.glowCentre
    property alias glowRadius: light.glowRadius

    // High contrast keeps to the system's own few colours.
    readonly property color ink: Theme.highContrast ? Theme.fg : "white"
    readonly property color quietInk: Theme.highContrast ? Theme.fg : Qt.rgba(1, 1, 1, 0.88)
    readonly property color edge: Theme.highContrast ? Theme.surface : shades.edge
    readonly property int radius: 20

    CoverShades {
        id: shades
    }

    ShaderEffect {
        id: light

        // Read by the shader, by name.
        property color edge: ground.edge
        property color middle: Theme.highContrast ? Theme.surface : shades.middle
        readonly property size itemSize: Qt.size(width, height)
        property point glowCentre
        property size glowRadius
        readonly property real cornerRadius: ground.radius

        anchors.fill: parent
        fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/coverground.frag.qsb"

        Behavior on edge {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.coverShades; easing: Motion.ease }
        }
        Behavior on middle {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.coverShades; easing: Motion.ease }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: Theme.highContrast
        radius: ground.radius
        color: "transparent"
        border.width: 1
        border.color: Theme.stroke
    }
}
