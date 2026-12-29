import QtQuick
import LastMusicPlayer

// Folds of silk in the colours of `look`, painted live by the graphics card. The owner
// moves `seconds` on; while it stands still, so does the cloth.
ShaderEffect {
    id: silk

    required property silkLook look
    property real radius: Theme.radius2xl
    // How dark the foot is, for words that stand on it: 0 to 1.
    property real foot: 1
    // How many times more folds than on a tall card.
    property real folds: 1
    // Lays the folds in a way of their own.
    property real seed: silk.look.seed

    readonly property int dyeing: Motion.reduced ? 0 : 450

    // Read by the shader, by name.
    property real seconds: 0
    property color deep: silk.look.deep
    property color body: silk.look.body
    property color warm: silk.look.warm
    property color light: silk.look.light
    readonly property size itemSize: Qt.size(width, height)
    readonly property real cornerRadius: silk.radius

    // The colours of a cover arrive after it: the cloth takes them on softly.
    Behavior on deep { ColorAnimation { duration: silk.dyeing } }
    Behavior on body { ColorAnimation { duration: silk.dyeing } }
    Behavior on warm { ColorAnimation { duration: silk.dyeing } }
    Behavior on light { ColorAnimation { duration: silk.dyeing } }

    fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/silk.frag.qsb"
}
