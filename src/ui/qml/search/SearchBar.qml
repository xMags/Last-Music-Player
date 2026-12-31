pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// The bar over Browse: the search box, always there, with its panel of recent searches and
// suggestions under it, and the tabs of the results.
Item {
    id: bar

    // What scrolls behind the bar.
    required property Flickable backdrop

    // Kept free at the bar's end, where the window's own buttons may stand.
    property real reservedEnd: 0

    readonly property bool wanted: App.navigator.currentKind === Route.Browse
    readonly property bool showsTabs: ["results", "searching"].includes(App.search.state) && App.search.tabs.length > 0
    // The panel stays shut until the box is asked for, whatever focus does.
    property bool open: false
    readonly property string shownTab: App.search.tab
    readonly property int spaceOverBox: 18
    readonly property int spaceUnderBox: 8
    readonly property int boxRowHeight: spaceOverBox + box.height + spaceUnderBox
    // The box stands in the middle, or as far from it as the window's buttons ask.
    readonly property real roomEnd: width - Math.max(Theme.contentGutter + Theme.contentScrollLane, reservedEnd + 14)

    // Where the box is in the window: the bar lies on the title strip, which drags the window
    // everywhere else.
    signal controlsMoved(var places)
    // Other results are on show, which start at their top.
    signal startedOver()

    implicitHeight: boxRowHeight + (showsTabs ? tabs.implicitHeight : 0)
    visible: wanted

    function reportControls() {
        bar.controlsMoved(bar.visible ? [box.mapToItem(null, 0, 0, box.width, box.height)] : [])
    }

    function openPanel() {
        if (bar.open)
            return
        bar.open = true
        App.searchBox.enter()
    }

    function closePanel() {
        if (!bar.open)
            return
        bar.open = false
        App.searchBox.leave()
    }

    // The box, its panel, or a menu or dialog over the window.
    function holds(item: Item): bool {
        for (let one = item; one !== null; one = one.parent) {
            if (one === bar || one === bar.Overlay.overlay)
                return true
        }
        return false
    }

    onShownTabChanged: bar.startedOver()
    onVisibleChanged: {
        Qt.callLater(bar.reportControls)
        if (!bar.visible)
            bar.closePanel()
    }

    Binding {
        target: PageHeadings
        property: "searchBarHeight"
        value: bar.visible ? bar.height - Theme.titleBarHeight : 0
    }

    Connections {
        target: bar.Window.window

        function onActiveFocusItemChanged() {
            const item = bar.Window.activeFocusItem
            if (bar.open && item !== null && !bar.holds(item))
                bar.closePanel()
        }
    }

    Connections {
        target: App.searchBox

        function onFocusRequested() {
            box.focusField()
            bar.openPanel()
        }

        function onPicked() {
            bar.open = false
            box.leaveField()
        }
    }

    Connections {
        target: App.search

        function onQueryChanged() {
            bar.startedOver()
        }
    }

    // A click beside the open panel only closes it.
    MouseArea {
        parent: bar.parent
        anchors.fill: parent
        // Over the page and under the bar.
        z: bar.z - 0.5
        visible: bar.open && panel.wanted
        acceptedButtons: Qt.AllButtons
        onPressed: bar.closePanel()
        onWheel: wheel => wheel.accepted = true
    }

    HoverHandler { blocking: true }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onPressed: bar.closePanel()
    }

    BarGlass {
        opacity: bar.backdrop.contentY > 0 ? 1 : 0
        visible: opacity > 0
        backdrop: bar.backdrop

        Behavior on opacity {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }
    }

    SearchField {
        id: box

        readonly property real room: bar.roomEnd - Theme.contentGutter

        x: Direction.place(Math.max(Theme.contentGutter, Math.min((bar.width - width) / 2, bar.roomEnd - width)),
                           width, bar.width)
        y: bar.spaceOverBox
        width: Math.min(implicitWidth, room)
        pill: true
        companion: panel
        // Links only lead somewhere where they can be imported.
        placeholderText: {
            if (App.source.onlyThisPc)
                return qsTr("Search the music on this PC")
            return App.capabilities.importFromLink ? qsTr("Search songs, artists, albums, links…")
                                                   : qsTr("Search songs, artists, albums…")
        }
        shortcutHint: qsTr("Ctrl + K")
        text: App.searchBox.text
        onXChanged: Qt.callLater(bar.reportControls)
        onWidthChanged: Qt.callLater(bar.reportControls)
        onQueryEdited: text => {
            App.searchBox.text = text
            bar.openPanel()
        }
        onSubmitted: App.searchBox.submit()

        Keys.onUpPressed: panel.move(-1)
        Keys.onDownPressed: {
            if (bar.open)
                panel.move(1)
            else
                bar.openPanel()
        }
        Keys.onEscapePressed: event => {
            event.accepted = bar.open
            bar.closePanel()
        }
        Keys.onMenuPressed: panel.openCurrentMenu()

        // Sees every click first and leaves it to the box.
        MouseArea {
            anchors.fill: parent
            onPressed: mouse => {
                bar.openPanel()
                mouse.accepted = false
            }
        }
    }

    ResultTabs {
        id: tabs

        anchors.bottom: parent.bottom
        x: Direction.place(Theme.contentGutter, width, bar.width)
        width: bar.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        visible: bar.showsTabs
    }

    SearchPanel {
        id: panel

        x: box.x
        y: box.y + box.height + 8
        width: box.width
        mostHeight: bar.parent.height - bar.y - y - 16
        open: bar.open
    }
}
