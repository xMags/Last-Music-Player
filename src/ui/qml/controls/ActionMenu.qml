pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// An action menu (floating-menu.ts; styles.css 885-978): a surface with an
// icon column, group dividers and a short drop-in, kept 8px inside the window.
// Arrow keys, Home and End move between enabled items, Enter picks one, Tab and
// Escape close it. A press outside closes it, so only one is open at a time.
// A menu taller than the window scrolls.
T.Popup {
    id: menu

    required property MenuItemListModel items
    // What is chosen here, above the items; empty for a menu of actions.
    property string heading: ""
    property bool trailingCheck: false
    property int currentIndex: -1
    // The keyboard is driving the menu: show the focus ring on the current item.
    property bool keyboardActive: false
    // Set by openAbove: the top of the item the menu stays above, in the
    // parent's coordinates (NaN otherwise). The menu's height is known only
    // after it lays out, and changes when its items change while it is open.
    property real aboveTop: NaN
    // Where the menu's start edge stands: its left one, or its right one when
    // the app reads from right to left (x then follows the width).
    property real startX: 0

    // Open and not on its way out: `visible` lasts until it has faded away.
    property bool showing: false

    signal triggered(string itemId)

    // Opens with the top corner of its start edge at (x, y) in the menu's parent.
    function openAt(px, py) {
        aboveTop = NaN
        keyboardActive = false
        startAt(px)
        y = py
        open()
    }

    // Opens over `item`, as the keyboard's menu key does.
    function openBelow(item) {
        const point = item.mapToItem(parent, Direction.place(12, 0, item.width), 12)
        aboveTop = NaN
        startAt(point.x)
        y = point.y
        keyboardActive = true
        open()
    }

    // Opens with its bottom 8px above `item`'s top, start edges aligned (a
    // bar's button near the bottom of the window). It stays there as its height
    // changes (see aboveTop).
    function openAbove(item) {
        const point = item.mapToItem(parent, Direction.place(0, 0, item.width), 0)
        keyboardActive = false
        aboveTop = point.y
        startAt(point.x)
        y = point.y - height - 8
        open()
    }

    function startAt(px) {
        startX = px
        x = Direction.mirrored ? px - width : px
    }

    // The keys scroll a long menu along with the entry they go to.
    function showCurrent() {
        const entry = entries.itemAt(currentIndex)
        if (!entry || !scroller.overflows)
            return
        const lowest = entry.y
        const highest = entry.y + entry.height - scroller.height
        scroller.contentY = Math.max(highest, Math.min(scroller.contentY, lowest))
    }

    function pick(row) {
        const id = items.idAt(row)
        close()
        triggered(id)
    }

    margins: 8
    padding: 4
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside
    transformOrigin: Direction.mirrored ? T.Popup.TopRight : T.Popup.TopLeft
    // As wide as its longest label, within reason.
    implicitWidth: Math.min(320, Math.max(232, column.implicitWidth + leftPadding + rightPadding))
    implicitHeight: column.implicitHeight + topPadding + bottomPadding

    onAboutToShow: {
        showing = true
        scroller.contentY = 0
    }
    onAboutToHide: showing = false
    onOpened: currentIndex = items.firstEnabled()
    onWidthChanged: {
        if (Direction.mirrored)
            startAt(startX)
    }
    onHeightChanged: {
        if (!isNaN(aboveTop))
            y = aboveTop - height - 8
    }

    exit: PopupExit {}
    enter: Transition {
        enabled: !Motion.reduced
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.menuDuration; easing: Motion.menu }
        NumberAnimation { property: "scale"; from: 0.98; to: 1; duration: Motion.menuDuration; easing: Motion.menu }
        NumberAnimation { target: shift; property: "y"; from: -6; to: 0; duration: Motion.menuDuration; easing: Motion.menu }
    }

    background: Item {
        transform: Translate { id: shift }

        MenuSurface {
            anchors.fill: parent
        }
    }

    contentItem: Item {
        implicitWidth: column.implicitWidth
        implicitHeight: column.implicitHeight
        transform: Translate { y: shift.y }

        Keys.onPressed: event => {
            menu.keyboardActive = true
            if (event.key === Qt.Key_Down)
                menu.currentIndex = menu.items.nextEnabled(menu.currentIndex)
            else if (event.key === Qt.Key_Up)
                menu.currentIndex = menu.items.previousEnabled(menu.currentIndex)
            else if (event.key === Qt.Key_Home)
                menu.currentIndex = menu.items.firstEnabled()
            else if (event.key === Qt.Key_End)
                menu.currentIndex = menu.items.lastEnabled()
            else if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab)
                menu.close()
            else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Space) && menu.currentIndex >= 0)
                menu.pick(menu.currentIndex)
            else
                return
            menu.showCurrent()
            event.accepted = true
        }
        focus: true

        Flickable {
            id: scroller

            readonly property bool overflows: contentHeight > height

            anchors.fill: parent
            contentHeight: column.implicitHeight
            // A menu that fits keeps its dividers, which reach past its sides.
            clip: overflows
            interactive: overflows
            boundsBehavior: Flickable.StopAtBounds

            AppScrollBar.vertical: AppScrollBar {}

            WheelScroll { flickable: scroller }

            Column {
                id: column

                width: parent.width

                AppText {
                    width: parent.width
                    visible: menu.heading !== ""
                    leftPadding: 10
                    rightPadding: 12
                    topPadding: 8
                    bottomPadding: 6
                    text: menu.heading
                    font: Theme.brandLabel
                    color: Theme.fgTertiary
                }

                Repeater {
                    id: entries

                    model: menu.items

                    ActionMenuItem {
                        id: entry

                        width: column.width
                        trailingCheck: menu.trailingCheck
                        focusShown: entry.index === menu.currentIndex && menu.keyboardActive
                        onPicked: menu.pick(entry.index)
                    }
                }
            }
        }
    }
}
