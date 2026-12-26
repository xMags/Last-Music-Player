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
    // The tiles are still being asked for: `skeleton` holds their places.
    property bool pending: false
    property Component skeleton: TileSkeletons {
        columns: root.columns
        rowCount: Math.max(1, root.rowLimit)
    }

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

    Loader {
        width: parent.width
        active: root.pending
        visible: active
        sourceComponent: root.skeleton
    }

    TileGrid {
        id: grid

        width: parent.width
        visible: !root.pending
    }
}
