import QtQuick

// Tiles in rows of four, two when narrow. Tiles take their width from
// `tileWidth` and, with a row limit, show only while shows() has them.
Grid {
    id: root

    property alias model: tiles.model
    property alias delegate: tiles.delegate
    // How many rows show; 0 for all of them.
    property int rowLimit: 0

    // Only as many as fill whole rows, once there is one.
    property bool wholeRows: false
    // On a page that is wide enough.
    property int mostColumns: 4

    readonly property real tileWidth: (width - spacing * (columns - 1)) / columns
    readonly property int shownCount: {
        const wanted = rowLimit > 0 ? Math.min(tiles.count, rowLimit * columns) : tiles.count
        return wholeRows && wanted > columns ? wanted - wanted % columns : wanted
    }
    readonly property bool hasMore: tiles.count > shownCount

    function shows(index: int): bool {
        return index < root.shownCount
    }

    columns: width < 660 ? 2 : mostColumns
    spacing: 12

    Repeater {
        id: tiles
    }
}
