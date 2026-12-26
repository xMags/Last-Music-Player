pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A heading over a TileGrid.
Column {
    id: root

    required property string title
    property string linkText: ""
    property alias model: grid.model
    property alias delegate: grid.delegate
    property alias rowLimit: grid.rowLimit

    readonly property alias columns: grid.columns
    readonly property alias tileWidth: grid.tileWidth
    readonly property alias hasMore: grid.hasMore

    signal linkClicked()

    function shows(index: int): bool {
        return grid.shows(index)
    }

    spacing: 12

    SectionHeader {
        width: parent.width
        title: root.title
        linkText: root.linkText
        onLinkClicked: root.linkClicked()
    }

    TileGrid {
        id: grid

        width: parent.width
    }
}
