import QtQuick
import LastMusicPlayer

// How far a new list of cards has come in, from 0 to 1: they fade in and rise.
NumberAnimation {
    id: arrival

    property real progress: 1
    readonly property real rise: 8 * (1 - progress)

    function begin() {
        if (!Motion.reduced)
            arrival.restart()
    }

    target: arrival
    property: "progress"
    from: 0
    to: 1
    duration: Motion.radioArrive
    easing: Motion.standard
}
