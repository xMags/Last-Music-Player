import QtQuick
import LastMusicPlayer

// The ground the pages lie on: one plain colour up to the window's top, with a
// hairline towards the sidebar.
Rectangle {
    color: Theme.page

    Rectangle {
        anchors.left: parent.left
        width: 1
        height: parent.height
        color: Theme.divider
    }
}
