import QtQuick
import LastMusicPlayer

// The pages' ground in the current theme.
GallerySection {
    id: root

    title: qsTr("Content panel")

    ContentPanel {
        width: root.width
        height: 220
    }
}
