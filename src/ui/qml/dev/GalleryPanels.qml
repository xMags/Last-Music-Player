import QtQuick
import LastMusicPlayer

// The pages' ground in the current theme, alone and beside the queue rail.
GallerySection {
    id: root

    title: qsTr("Content panel")

    Row {
        anchors.left: parent.left
        spacing: 20

        ContentPanel {
            width: (root.width - 20) / 2
            height: 220
        }

        ContentPanel {
            width: (root.width - 20) / 2
            height: 220
            besideRail: true
        }
    }
}
