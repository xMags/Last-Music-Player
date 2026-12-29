import QtQuick
import LastMusicPlayer

// The ground the pages lie on: one plain colour up to the window's top, with a
// hairline towards the sidebar and towards the queue rail when that has a column.
Rectangle {
    id: panel

    property bool besideRail: false

    color: Theme.page

    Rectangle {
        anchors.left: parent.left
        width: 1
        height: parent.height
        color: Theme.divider
    }

    Rectangle {
        anchors.right: parent.right
        visible: panel.besideRail
        width: 1
        height: parent.height
        color: Theme.divider
    }
}
