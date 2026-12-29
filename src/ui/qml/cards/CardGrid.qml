import QtQuick
import LastMusicPlayer

// A grid of cards (.lib-grid, views.css 255-260): as many columns as fit at
// 160px or more, sharing the width (repeat(auto-fill, minmax(160px, 1fr))),
// 20px between columns and 24px between rows. It scrolls itself, so only
// the visible cards exist; `header` sits above the first row.
//
// Delegates read `cellSize` for their width.
GridView {
    id: grid

    // The item the scroll bar is drawn in, at its right edge (the page, so
    // the bar sits in the page's padding rather than over the cards).
    property Item scrollBarHost: null
    // Passed to the scroll bar (AppScrollBar.laneTopMargin).
    property real scrollLaneTopMargin: 0
    // The wheel or the scroll bar moved the grid. Neither starts a
    // Flickable movement (movementStarted), so views that hold a place
    // until the user scrolls listen here too.
    signal userScrolled()

    // Shows the grid from `offset` below its header's top and holds it there
    // until it is scrolled (a tab or filter in the header changed it).
    function startAt(offset: real) {
        place.start(offset)
    }

    // Read from right to left, the view can end up one column to the side when its columns change.
    function returnToStartEdge() {
        if (Direction.mirrored)
            contentX = -leftMargin
    }

    onCellWidthChanged: Qt.callLater(returnToStartEdge)
    onUserScrolled: place.release()
    // A key moves the current card and the grid with it. Not on
    // currentIndex itself: a model swapped under the grid moves that too.
    Keys.onPressed: event => {
        place.release()
        event.accepted = false
    }

    readonly property StartPlace place: StartPlace {
        flickable: grid
    }
    readonly property int columns: Math.max(1, Math.floor((width + columnGap) / (minimumCardWidth + columnGap)))
    readonly property real cardWidth: (width - (columns - 1) * columnGap) / columns
    property int minimumCardWidth: 160
    property int columnGap: 20
    property int rowGap: 24
    // The text under each cover (two lines).
    property int textHeight: 22 + 18
    property real cardHeight: cardWidth + 12 + textHeight

    // The view rounds down how many cells fit, and inexact shares can add up to a touch over
    // the width, which cost it the last column.
    readonly property real roundingSlack: 1e-11

    cellWidth: cardWidth + columnGap - roundingSlack
    cellHeight: cardHeight + rowGap
    // The last column has no gap after it.
    // Read from right to left, the view counts one column fewer than it shows
    // when it places its cells; the margins bring them back into its width.
    leftMargin: Direction.mirrored ? cardWidth : 0
    rightMargin: Direction.mirrored ? -cellWidth : -columnGap
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    reuseItems: true

    AppScrollBar.vertical: AppScrollBar {
        parent: grid.scrollBarHost !== null ? grid.scrollBarHost : grid
        x: Direction.place(parent.width - width, width, parent.width)
        y: grid.scrollBarHost !== null ? grid.mapToItem(grid.scrollBarHost, 0, 0).y : 0
        height: grid.height
        laneTopMargin: grid.scrollLaneTopMargin
        // Its host may still show when the grid does not.
        visible: grid.visible && size < 1
        onPressedChanged: {
            if (pressed)
                grid.userScrolled()
        }
    }

    WheelScroll {
        flickable: grid
        onScrolled: grid.userScrolled()
    }
}
