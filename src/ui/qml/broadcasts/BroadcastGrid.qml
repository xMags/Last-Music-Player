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
    property alias minimumCardWidth: grid.minimumCardWidth
    property alias columnGap: grid.columnGap
    property alias rowGap: grid.rowGap
    property alias cardHeight: grid.cardHeight
    property alias scrollLaneTopMargin: grid.scrollLaneTopMargin
    // How far the view is below the header's top.
    readonly property real scrolled: root.offset()
    readonly property alias columns: grid.columns
    readonly property alias cardWidth: grid.cardWidth
    readonly property alias cellWidth: grid.cellWidth
    readonly property alias cellHeight: grid.cellHeight
    readonly property alias contentWidth: grid.width
    // Where the grid starts, from the left.
    readonly property alias contentX: grid.x

    // Less than a screen of cards is left below the view: time for more of them.
    signal endNeared()

    function checkEnd() {
        if (grid.nearEnd)
            root.endNeared()
    }

    // Stays as far down as it is while its cards give way to others.
    function keepPlace() {
        grid.startAt(grid.place.holding ? grid.place.offset : root.offset())
    }

    // Asked while the view moves, when `scrolled` may not have followed yet.
    function offset(): real {
        return grid.contentY - grid.originY + grid.topMargin
    }

    // Opens at the top and stays there while the header takes its size: on its
    // own a grid keeps its place by its cards, so placeholders in the header
    // would push the heading out of sight.
    Component.onCompleted: {
        if (!App.navigator.returning)
            grid.startAt(0)
    }

    // The first cards send the grid back to its top: it stays as far down as
    // the user scrolled among their placeholders.
    onPendingChanged: {
        if (!root.pending && !grid.place.holding)
            grid.startAt(root.pendingOffset)
        root.pendingOffset = 0
    }

    ScrollMemory {
        target: grid
    }

    CardGrid {
        id: grid

        readonly property bool nearEnd: count > 0 && contentHeight - (contentY - originY) < 2 * height

        x: Direction.place(Theme.contentGutter, width, root.width)
        width: root.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        height: root.height
        // The header and the cards may reach into the gutters, and cards go on a little above
        // the view, where the page's bar still blurs them.
        clip: false
        displayMarginBeginning: Theme.titleBarHeight
        bottomMargin: 32
        scrollBarHost: root
        // Later, as neither is a moment to add cards in. The height tells when those that
        // came were too few to fill the view.
        onNearEndChanged: Qt.callLater(root.checkEnd)
        onContentHeightChanged: Qt.callLater(root.checkEnd)
        // While it holds its place, it moves on its own as the header takes its
        // size: none of that is the user's scrolling.
        onContentYChanged: {
            if (root.pending && grid.count === 0 && !grid.place.holding)
                root.pendingOffset = root.offset()
        }
    }
}
