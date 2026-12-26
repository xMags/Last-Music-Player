import QtQuick
import LastMusicPlayer

// The grid of a page that is one long list of cards: the content panel's
// gutters, the scroll bar in its lane, and the place kept for Back.
Item {
    id: root

    property alias model: grid.model
    property alias delegate: grid.delegate
    property alias header: grid.header
    readonly property alias cardWidth: grid.cardWidth
    readonly property alias cellWidth: grid.cellWidth
    readonly property alias cellHeight: grid.cellHeight
    readonly property alias contentWidth: grid.width

    ScrollMemory {
        target: grid
    }

    CardGrid {
        id: grid

        x: Direction.place(Theme.contentGutter, width, root.width)
        width: root.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        height: root.height
        bottomMargin: 32
        scrollBarHost: root
        scrollLaneTopMargin: Theme.radius2xl
    }
}
