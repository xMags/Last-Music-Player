pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Under the search box: what was searched for lately, or suggestions for what is typed. The
// caret stays in the box, whose arrow keys and Enter pick a row here.
Item {
    id: panel

    property bool open: false
    // As far down as the window has room.
    required property real mostHeight

    readonly property string shownState: App.searchBox.state
    readonly property bool recent: shownState === "recent"
    // Nothing shows before there is something to show.
    readonly property bool wanted: shownState !== "" && shownState !== "looking"
    readonly property int margin: 10

    height: Math.min(mostHeight, head.height + (note.visible ? note.height : rows.contentHeight) + 2 * margin)
    opacity: open && wanted ? 1 : 0
    visible: opacity > 0

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.popupLeave; easing: Motion.ease }
    }

    function move(step: int) {
        App.searchBox.moveCurrent(step)
        if (App.searchBox.current >= 0)
            rows.positionViewAtIndex(App.searchBox.current, ListView.Contain)
    }

    function openMenu(row: int, item: Item, at: point, fromKeyboard: bool) {
        if (App.searchBox.prepareSongMenu(row)) {
            menus.open(item, at.x, at.y, fromKeyboard)
            return
        }
        const online = App.searchBox.onlineCard(row)
        const page = App.searchBox.libraryPage(row)
        if (online !== null)
            menus.openCard(online, 0, item, at, fromKeyboard)
        else if (page.kind !== undefined)
            libraryMenu.openFor(item, at, fromKeyboard, page.kind, page.key, page.title)
    }

    function openCurrentMenu() {
        const item = rows.itemAtIndex(App.searchBox.current)
        if (panel.visible && item !== null)
            panel.openMenu(App.searchBox.current, item, Qt.point(Direction.place(24, 0, item.width), item.height / 2), true)
    }

    BoxShadow {
        anchors.fill: parent
        layers: Theme.shadowMenu
        radius: ground.radius
    }

    Rectangle {
        id: ground

        anchors.fill: parent
        radius: 18
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke
    }

    // Clicks between the rows end here.
    HoverHandler { blocking: true }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    Item {
        id: head

        x: panel.margin
        y: panel.margin
        width: panel.width - 2 * panel.margin
        height: panel.recent ? 38 : App.searchBox.canLookOnline ? 46 : 0

        AppText {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            visible: panel.recent
            text: qsTr("Recent")
            font: Theme.sideTitle
            color: Theme.fg
            Accessible.role: Accessible.Heading
        }

        LinkButton {
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            visible: panel.recent
            focusPolicy: Qt.TabFocus
            text: qsTr("Clear")
            labelFont: Theme.episodeLabel
            labelColor: Theme.danger
            onClicked: App.searchBox.clearRecent()
        }

        SegmentedControl {
            anchors.left: parent.left
            visible: !panel.recent && App.searchBox.canLookOnline
            compact: true
            choices: [qsTr("Everywhere"), qsTr("Your library")]
            currentIndex: App.searchBox.inLibrary ? 1 : 0
            onActivated: index => App.searchBox.inLibrary = index === 1
        }
    }

    AppText {
        id: note

        anchors.top: head.bottom
        x: panel.margin
        width: panel.width - 2 * panel.margin
        visible: ["nothing", "failed"].includes(panel.shownState)
        padding: 10
        topPadding: 14
        bottomPadding: 14
        text: {
            if (panel.shownState === "failed")
                return qsTr("Search unavailable")
            const typed = App.searchBox.text.trim()
            return App.searchBox.inLibrary ? qsTr("Nothing in your library for “%1”").arg(typed)
                                           : qsTr("Nothing for “%1”").arg(typed)
        }
        font: Theme.body
        color: Theme.fgSecondary
        wrapMode: Text.Wrap
        maximumLineCount: 2
        elide: Text.ElideRight
    }

    ListView {
        id: rows

        anchors.top: head.bottom
        anchors.bottom: parent.bottom
        anchors.bottomMargin: panel.margin
        x: panel.margin
        width: panel.width - 2 * panel.margin
        visible: !note.visible
        clip: contentHeight > height
        boundsBehavior: Flickable.StopAtBounds
        interactive: contentHeight > height
        keyNavigationEnabled: false
        model: App.searchBox.rows

        WheelScroll { flickable: rows }

        delegate: SearchPanelRow {
            id: row

            width: rows.width
            chosen: App.searchBox.current === index
            removable: panel.recent
            onClicked: App.searchBox.open(index)
            onRemoveRequested: App.searchBox.remove(index)
            onMenuRequested: (at, fromKeyboard) => panel.openMenu(row.index, row, at, fromKeyboard)
        }
    }

    CardMenus {
        id: menus
    }

    LibraryCardMenu {
        id: libraryMenu
    }
}
