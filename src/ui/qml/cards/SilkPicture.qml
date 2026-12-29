import QtQuick
import LastMusicPlayer

// Folds of silk in a mix's colours, painted live by the graphics card. The owner
// moves `seconds` on; while it stands still, so does the cloth.
ShaderEffect {
    id: silk

    required property silkLook look
    property real radius: Theme.radius2xl

    // Read by the shader, by name.
    property real seconds: 0
    readonly property color deep: silk.look.deep
    readonly property color body: silk.look.body
    readonly property color warm: silk.look.warm
    readonly property color light: silk.look.light
    readonly property real seed: silk.look.seed
    readonly property size itemSize: Qt.size(width, height)
    readonly property real cornerRadius: silk.radius

    fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/silk.frag.qsb"
}
