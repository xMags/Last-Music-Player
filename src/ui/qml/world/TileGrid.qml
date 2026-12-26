import QtQuick

// Tiles in rows of four, two when narrow. Tiles take their width from
// `tileWidth` and, with a row limit, show only while shows() has them.
Grid {
    id: root

    property alias model: tiles.model
    property alias delegate: tiles.delegate
    // How many rows show; 0 for all of them.
    property int rowLimit: 0

    readonly property real tileWidth: (width - spacing * (columns - 1)) / columns
    readonly property int shownCount: rowLimit > 0 ? Math.min(tiles.count, rowLimit * columns) : tiles.count
    readonly property bool hasMore: tiles.count > shownCount

    function shows(index: int): bool {
        return index < root.shownCount
    }

    columns: width < 660 ? 2 : 4
    spacing: 12

    Repeater {
        id: tiles
    }
}
