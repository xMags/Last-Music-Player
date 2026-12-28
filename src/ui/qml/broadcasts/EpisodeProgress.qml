import QtQuick
import LastMusicPlayer

// How far an episode was heard: a thin line that fills in `ink`.
Rectangle {
    id: line

    required property real progress
    property color ink: Theme.accentColor

    implicitWidth: 84
    implicitHeight: 4
    radius: height / 2
    color: Qt.alpha(line.ink, 0.22)
    Accessible.role: Accessible.ProgressBar
    Accessible.name: qsTr("%1% played").arg(Math.round(line.progress * 100))

    Rectangle {
        anchors.left: parent.left
        width: Math.max(height, parent.width * Math.min(1, line.progress))
        height: parent.height
        radius: parent.radius
        color: line.ink
    }
}
