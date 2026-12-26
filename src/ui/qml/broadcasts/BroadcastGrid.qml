import QtQuick
import LastMusicPlayer

// The grid of a page that is one long list of cards: the content panel's
// gutters, the scroll bar in its lane, and the place kept for Back.
Item {
    id: root

    property alias model: grid.model
    property alias delegate: grid.delegate
    property alias header: grid.header
    // The cards are still being asked for; the header has placeholders for them.
    property bool pending: false
    // How far the view is scrolled among the placeholders.
    property real pendingOffset: 0
    readonly property alias cardWidth: grid.cardWidth
    readonly property alias cellWidth: grid.cellWidth
    readonly property alias cellHeight: grid.cellHeight
    readonly property alias contentWidth: grid.width

    // Opens at the top and stays there while the header takes its size: on its
    // own a grid keeps its place by its cards, so placeholders in the header
    // would push the heading out of sight.
    Component.onCompleted: {
        if (!App.navigator.returning)
            grid.startAt(0)
    }

    // The first cards send the grid back to its top: it stays as far down as
    // it was scrolled among their placeholders.
    onPendingChanged: {
        if (!root.pending)
            grid.startAt(root.pendingOffset)
        root.pendingOffset = 0
    }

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
        onContentYChanged: {
            if (root.pending && grid.count === 0)
                root.pendingOffset = grid.contentY - grid.originY + grid.topMargin
        }
    }
}
