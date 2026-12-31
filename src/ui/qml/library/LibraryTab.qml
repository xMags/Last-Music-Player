import QtQuick
import LastMusicPlayer

// The place of one page of the Library: made on the first visit and kept, so that going
// back to it costs nothing.
Loader {
    id: place

    required property string tab
    readonly property bool shown: !App.library.empty && App.library.tab === place.tab

    anchors.fill: parent
    active: false
    visible: shown

    onShownChanged: {
        if (place.shown)
            place.active = true
    }
    Component.onCompleted: place.active = place.shown
}
