pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A heading over a TileGrid.
Column {
    id: root

    required property string title
    // The title leads to all of it.
    property bool opensAll: false
    property alias model: grid.model
    property alias delegate: grid.delegate
    property alias rowLimit: grid.rowLimit
    property alias wholeRows: grid.wholeRows
    property alias mostColumns: grid.mostColumns
    // The tiles are still being asked for: `skeleton` holds their places.
    property bool pending: false
    property Component skeleton: TileSkeletons {
        columns: root.columns
        rowCount: Math.max(1, root.rowLimit)
    }

    readonly property alias columns: grid.columns
    readonly property alias tileWidth: grid.tileWidth
    readonly property alias hasMore: grid.hasMore

    signal allRequested()

    function shows(index: int): bool {
        return grid.shows(index)
    }

    spacing: 12

    SectionHeader {
        width: parent.width
        title: root.title
        opensAll: root.opensAll
        onAllRequested: root.allRequested()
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
