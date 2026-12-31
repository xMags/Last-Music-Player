pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The Up Next rows (views/queue.ts 395-685; list-flip.ts), shared by the
// queue rail and the full-screen side panel. A click plays the row; a press
// that is held or moves up or down carries it to a new place (QueueRowDrag);
// one pulled left removes it (see below);
// right click, the "..." button, the Menu key and Shift+F10 open its menu.
// When the queue changes, rows glide to their new places, new rows slide in
// from the right one after another, and rows that left fade and shrink away.
//
// The songs autoplay added come last, under a heading of their own. The rows stay
// evenly spaced for the list; those below the heading are drawn further down, so the
// heading keeps still while songs come and go around it.
//
// The list is 8px wider than its column on each side, as the rows reach
// 8px past the text (.queue-item margin 0 -8px); `listHeader` is laid out
// inside those 8px. `onDark` takes the full-screen player's colours.
//
// A row pressed and pulled left (also once held) is swiped: past a third of
// its width a release removes it, with Undo in the toast as from its menu.
Item {
    id: root

    property Component listHeader: null
    property bool onDark: false
    property bool showScrollBar: false
    property alias bottomMargin: list.bottomMargin

    readonly property color titleColor: onDark ? Theme.fullscreenText : Theme.fg
    readonly property color subColor: onDark ? Theme.fullscreenTertiaryText : Theme.fgTertiary
    readonly property color hoverColor: onDark ? Theme.fullscreenRowHover : Theme.hover

    readonly property real rowHeight: 44 + 2 * 6
    // How far outside the view the list keeps its rows.
    readonly property real keptRows: 320
    readonly property real headingRoom: App.queueRail.showsAutoplay ? autoplayHeading.implicitHeight : 0

    ListView {
        id: list

        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: App.queueRail.queue
        // The view would give its current row the focus, and with it the keyboard's ring.
        currentIndex: -1
        // Rows drawn further down are still in sight when their own place has left it.
        displayMarginBeginning: root.headingRoom
        // A carried row holds the pointer: the list must not let go of it while it scrolls.
        cacheBuffer: root.keptRows + Math.abs(drag.liftOffset)

        T.ScrollBar.vertical: AppScrollBar {
            // Just outside the rows, in the panel's padding.
            parent: root
            x: Direction.place(root.width, width, root.width)
            height: root.height
            visible: root.showScrollBar && size < 1
        }

        header: Item {
            // ListView keeps its position when the header changes height, which
            // left the list scrolled by the difference (the header's top cut
            // off). A list that was at the top stays at the top.
            property real shownHeight: 0

            width: list.width
            height: headerLoader.height
            onHeightChanged: { if (list.contentY <= 1 - shownHeight) list.contentY = -height; shownHeight = height }

            Loader {
                id: headerLoader

                x: 8
                width: parent.width - 2 * 8
                sourceComponent: root.listHeader
            }
        }

        footer: Item {
            width: list.width
            height: root.headingRoom + (empty.visible ? empty.implicitHeight : 0)

            AppText {
                id: empty

                x: 8
                width: parent.width - 2 * 8
                visible: list.count === 0 && !App.queueRail.showsAutoplay
                topPadding: 24
                bottomPadding: 24
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("No songs up next")
                font: Theme.trackTitle
                color: root.onDark ? Theme.fullscreenEmptyText : Theme.fgSecondary
                wrapMode: Text.Wrap
            }
        }

        add: Transition {
            id: entering

            enabled: !Motion.reduced

            SequentialAnimation {
                PropertyAction { property: "opacity"; value: 0 }
                PropertyAction { property: "x"; value: Direction.mirrored ? -Motion.listEnterShift : Motion.listEnterShift }
                PauseAnimation { duration: Motion.listEnterDelay + (entering.ViewTransition.index - entering.ViewTransition.targetIndexes[0]) * Motion.listEnterStagger }
                ParallelAnimation {
                    NumberAnimation { property: "opacity"; to: 1; duration: Motion.listGlide; easing: Motion.water }
                    NumberAnimation { property: "x"; to: 0; duration: Motion.listGlide; easing: Motion.water }
                }
            }
        }

        remove: Transition {
            enabled: !Motion.reduced

            NumberAnimation { property: "opacity"; to: 0; duration: Motion.listLeave; easing: Motion.easeIn }
            NumberAnimation { property: "scale"; to: Motion.listLeaveScale; duration: Motion.listLeave; easing: Motion.easeIn }
            NumberAnimation { property: "x"; to: Direction.mirrored ? Motion.listLeaveShift : -Motion.listLeaveShift; duration: Motion.listLeave; easing: Motion.easeIn }
        }

        move: Transition {
            enabled: !Motion.reduced

            NumberAnimation { property: "y"; duration: Motion.listGlide; easing: Motion.water }
        }

        // An interrupted entrance must not leave a row faded or shifted.
        displaced: Transition {
            enabled: !Motion.reduced

            NumberAnimation { property: "y"; duration: Motion.listGlide; easing: Motion.water }
            NumberAnimation { property: "opacity"; to: 1; duration: Motion.listGlide; easing: Motion.water }
            NumberAnimation { property: "x"; to: 0; duration: Motion.listGlide; easing: Motion.water }
            NumberAnimation { property: "scale"; to: 1; duration: Motion.listGlide; easing: Motion.water }
        }

        delegate: QueueRow {
            id: row

            width: list.width
            Binding on headingShift {
                // A row on its way out has no place any more and stays where it was.
                when: row.index >= 0
                value: row.index >= App.queueRail.ownCount ? root.headingRoom : 0
                restoreMode: Binding.RestoreNone
            }
            lifted: drag.dragging && drag.liftedRow === row.index
            carried: row.lifted ? drag.liftOffset : 0
            dropEdge: drag.dragging && !row.lifted && row.index === drag.targetRow ? (drag.targetRow < drag.liftedRow ? -1 : 1) : 0
            swiping: drag.swipedRow === row.index
            swipe: !row.swiping ? 0 : Direction.mirrored ? -drag.swipeOffset : drag.swipeOffset
            swipeArmed: row.swiping && drag.swipeArmed
            onDark: root.onDark
            titleColor: root.titleColor
            subColor: root.subColor
            hoverColor: root.hoverColor
            onPressedAt: at => drag.press(row.index, row.rowKey, row.y, root.dragPoint(row.mapToItem(list.contentItem, at)), row.mapToItem(list, at).y)
            onMovedTo: at => drag.move(root.dragPoint(row.mapToItem(list.contentItem, at)), row.mapToItem(list, at).y)
            onReleased: drag.release()
            onCanceled: drag.cancel()
            onActivated: App.queueRail.playRow(row.index, row.rowKey)
            onMenuRequested: (at, fromKeyboard) => root.openMenu(row, at, fromKeyboard)
        }

        // Where the first row stands in the content.
        Item {
            parent: list.contentItem
            y: list.originY + (list.headerItem ? list.headerItem.height : 0)
            z: 1

            AutoplayHeading {
                id: autoplayHeading

                x: 8
                y: App.queueRail.ownCount * root.rowHeight
                width: list.width - 2 * 8
                enabled: App.queueRail.showsAutoplay
                visible: opacity > 0
                opacity: App.queueRail.showsAutoplay ? 1 : 0
                onDark: root.onDark

                Behavior on y {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.listGlide; easing: Motion.water }
                }
                Behavior on opacity {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: Motion.listLeave; easing: Motion.ease }
                }
            }
        }

        WheelScroll { flickable: list }
    }

    QueueRowDrag {
        id: drag

        rowHeight: root.rowHeight
        rowCount: list.count
        gapRow: App.queueRail.showsAutoplay ? App.queueRail.ownCount : -1
        gapHeight: root.headingRoom
        viewportHeight: list.height
        // About a third of the row's width.
        swipeThreshold: list.width * 0.35
        onTapped: (row, rowKey) => App.queueRail.playRow(row, rowKey)
        onDropped: (from, to, rowKey) => App.queueRail.moveRow(from, to, rowKey)
        onSwiped: (row, rowKey) => {
            const swipedRow = list.itemAtIndex(row) as QueueRow
            if (swipedRow)
                swipedRow.dismissing = true
            App.queueRail.removeRow(row, rowKey)
        }
    }

    // Near an edge while a row is carried, the list scrolls every frame.
    FrameAnimation {
        running: drag.scrollStep !== 0
        onTriggered: list.contentY = drag.scrolledContentY(list.contentY, list.originY, list.originY + list.contentHeight + list.bottomMargin - list.height)
    }

    ActionMenu {
        id: menu

        items: App.queueRail.menu
        onTriggered: itemId => App.queueRail.triggerMenu(itemId)
        onClosed: songMenus.disarmSoon()
    }

    // Where "Add to playlist" from a row's menu opens its playlist menu.
    TrackMenus {
        id: songMenus
    }

    // A swipe goes towards the row's start edge; the gesture knows it as left.
    function dragPoint(at: point): point {
        return Qt.point(Direction.place(at.x, 0, list.width), at.y)
    }

    function openMenu(row: QueueRow, at: point, fromKeyboard: bool) {
        if (!App.queueRail.prepareMenu(row.index, row.rowKey))
            return
        songMenus.arm(row, at.x, at.y)
        const place = row.mapToItem(root, at)
        menu.openAt(place.x, place.y)
        menu.keyboardActive = fromKeyboard
    }
}
