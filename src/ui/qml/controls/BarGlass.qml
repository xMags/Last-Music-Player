import QtQuick
import LastMusicPlayer

// The frosted glass of a bar over a scrolled page: what lies behind shows blurred, under the
// page's own colour.
Item {
    id: glass

    // What scrolls behind the bar.
    property Item backdrop: null

    anchors.fill: parent

    // Nothing shows sharp through the blur.
    Rectangle {
        anchors.fill: parent
        color: Theme.page
    }

    BackdropBlur {
        source: glass.backdrop
        blurPx: 24
        saturate: 1.5
    }

    Rectangle {
        anchors.fill: parent
        color: Qt.alpha(Theme.page, 0.7)
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.stroke
    }
}
