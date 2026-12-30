pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// The bar over every page of the Library, Downloads among them: the page's name in the middle,
// and at the end finding, sorting and, over the playlists, adding.
Item {
    id: bar

    // Kept free at the bar's end, where the window's own buttons may stand.
    property real reservedEnd: 0

    readonly property bool downloads: App.navigator.currentKind === Route.Offline
    // An opened downloaded album has the bar of a collection instead.
    readonly property bool wanted: App.navigator.currentKind === Route.Library
        || (downloads && App.offline.groupTitle === "")
    readonly property bool artists: !downloads && App.library.tab === "artists"
    readonly property bool accountArtists: artists && App.accountArtists.active
    readonly property bool playlists: !downloads && App.library.tab === "playlists"
    readonly property bool sorts: downloads ? App.offline.hasDownloads
        : ["artists", "albums", "songs", "history"].includes(App.library.tab)
    readonly property string pageName: downloads ? qsTr("Downloads") : App.library.title
    readonly property string query: downloads ? App.offline.findText
        : accountArtists ? App.accountArtists.query : App.library.findText

    readonly property bool menuOpen: choiceMenu.visible || sortMenu.visible || addMenu.visible
    property bool finding: false

    // Where its buttons are in the window: the bar lies on the title strip, which drags the
    // window everywhere else.
    signal controlsMoved(var places)

    implicitHeight: Theme.titleBarHeight + Theme.pageBarHeight
    visible: wanted

    function reportControls() {
        const shown = bar.visible ? [field, findButton, sortButton, addButton].filter(item => item.visible) : []
        bar.controlsMoved(shown.map(item => item.mapToItem(null, 0, 0, item.width, item.height)))
    }

    function find(text: string) {
        if (bar.downloads)
            App.offline.findText = text
        else if (bar.accountArtists)
            App.accountArtists.query = text
        else
            App.library.findText = text
    }

    function toggleFinding() {
        bar.finding = !bar.finding
        if (bar.finding)
            field.forceActiveFocus(Qt.OtherFocusReason)
        else
            bar.find("")
    }

    onVisibleChanged: Qt.callLater(bar.reportControls)
    onWidthChanged: Qt.callLater(bar.reportControls)
    // Another page starts without a search.
    onPageNameChanged: bar.finding = bar.query !== ""

    HoverHandler { blocking: true }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
    }

    Rectangle {
        anchors.fill: parent
        color: Theme.page
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.stroke
    }

    AppText {
        // In the middle, or as far from it as the buttons ask.
        readonly property real room: bar.width - bar.reservedSpace - tools.width - 12

        x: Direction.place(Math.max(Theme.contentGutter, Math.min((bar.width - width) / 2, room - width)), width, bar.width)
        width: Math.min(implicitWidth, room - Theme.contentGutter)
        anchors.verticalCenter: parent.verticalCenter
        text: bar.pageName
        font: Theme.sectionTitle
        color: Theme.fg
        elide: Text.ElideRight
        Accessible.role: Accessible.Heading
    }

    readonly property real reservedSpace: Math.max(22, reservedEnd + 8)

    component BarButton: IconButton {
        id: button

        required property string label

        implicitWidth: 34
        iconSize: 18
        ink: Theme.fg
        Accessible.name: label
        ToolTip.visible: button.hovered && !bar.menuOpen
        ToolTip.text: button.label
        ToolTip.delay: 500
        onVisibleChanged: Qt.callLater(bar.reportControls)
    }

    Row {
        id: tools

        x: Direction.place(bar.width - width - bar.reservedSpace, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        onXChanged: Qt.callLater(bar.reportControls)
        onWidthChanged: Qt.callLater(bar.reportControls)

        FindField {
            id: field

            visible: bar.finding
            width: Math.min(implicitWidth, Math.max(110, bar.width * 0.3))
            query: bar.query
            placeholderText: qsTr("Find in %1").arg(bar.pageName)
            onQueryCommitted: text => bar.find(text)
            onClosed: {
                bar.finding = false
                findButton.forceActiveFocus(Qt.OtherFocusReason)
            }
        }

        BarButton {
            id: findButton

            iconName: "browse"
            label: qsTr("Find")
            active: bar.finding
            onClicked: bar.toggleFinding()
        }

        BarButton {
            id: sortButton

            visible: bar.sorts
            iconName: "sort"
            label: bar.downloads || bar.accountArtists ? qsTr("Show") : qsTr("Sort")
            onClicked: bar.openSort()
        }

        BarButton {
            id: addButton

            visible: bar.playlists
            iconName: "plus"
            label: qsTr("Add")
            onClicked: bar.openAdd()
        }
    }

    function tickIf(chosen: bool): string {
        return chosen ? "check" : ""
    }

    function openSort() {
        ownItems.clear()
        if (bar.downloads) {
            const names = App.offline.tabs
            App.offline.tabKeys.forEach((key, row) => ownItems.addItem(key, names[row], bar.tickIf(App.offline.tab === key)))
        } else if (bar.accountArtists) {
            const view = App.accountArtists.view
            ownItems.addItem("default", qsTr("Top"), bar.tickIf(view === "default"))
            ownItems.addItem("followed", qsTr("Followed"), bar.tickIf(view === "followed"))
            ownItems.addItem("all", qsTr("All Artists"), bar.tickIf(view === "all"))
        } else {
            if (App.library.prepareSortMenu())
                bar.openUnder(sortMenu, sortButton)
            return
        }
        bar.openUnder(choiceMenu, sortButton)
    }

    // An account takes any link; without one, addons read playlists and albums.
    function openAdd() {
        const catalogue = App.capabilities.browseCatalogue
        addItems.clear()
        addItems.addItem("playlist", qsTr("New playlist"), "plus")
        if (!catalogue)
            addItems.addItem("album", qsTr("New album"), "album")
        if (App.capabilities.importFromLink && catalogue)
            addItems.addItem("import-link", qsTr("Import link"), "link", false, true)
        if (App.capabilities.importFromLink && !catalogue) {
            addItems.addItem("import-playlist", qsTr("Import playlist"), "link", false, true)
            addItems.addItem("import-album", qsTr("Import album"), "link")
        }
        bar.openUnder(addMenu, addButton)
    }

    // Below `button`, ending where it ends.
    function openUnder(menu: ActionMenu, button: Item) {
        const place = button.mapToItem(bar, Direction.place(button.width - menu.width, 0, button.width), button.height + 6)
        menu.openAt(place.x, place.y)
    }

    MenuItemListModel { id: ownItems }

    MenuItemListModel { id: addItems }

    ActionMenu {
        id: choiceMenu

        items: ownItems
        trailingCheck: true
        onTriggered: itemId => {
            if (bar.downloads)
                App.offline.tab = itemId
            else
                App.accountArtists.view = itemId
        }
    }

    ActionMenu {
        id: sortMenu

        items: App.library.sortMenu
        trailingCheck: true
        onTriggered: itemId => App.library.chooseSort(itemId)
    }

    ActionMenu {
        id: addMenu

        items: addItems
        onTriggered: itemId => {
            if (itemId === "playlist")
                App.collections.requestCreatePlaylist()
            else if (itemId === "album")
                App.collections.requestCreateAlbum()
            else
                App.collections.requestImportLink(itemId.replace("import-", ""))
        }
    }
}
