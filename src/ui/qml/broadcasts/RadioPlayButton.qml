import QtQuick
import LastMusicPlayer

// The dial's button: the tuned stop's name, which plays or pauses its stations.
WhitePill {
    id: control

    font: Theme.radioStop
    Accessible.name: control.playing ? qsTr("Pause %1").arg(control.text) : qsTr("Play %1").arg(control.text)
}
