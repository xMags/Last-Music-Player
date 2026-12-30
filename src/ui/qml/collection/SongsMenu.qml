import QtQuick
import LastMusicPlayer

// "..." of a page's songs: play them next, their order, how they are laid out, and what the
// page itself adds. The order and the layout in use are ticked.
ActionMenu {
    id: menu

    property bool canPlay: true
    // Names of the orders on offer; empty for none.
    property list<string> sorts: []
    property int sort: 0
    // The page's own items: {id, label, danger}.
    property var extras: []

    readonly property string layout: App.settings.trackView !== "list" ? "grid"
        : App.collection.compact ? "compact" : "list"

    signal playNextRequested()
    signal queueRequested()
    signal sortChosen(int index)
    signal extraChosen(string itemId)

    // Below `button`, ending where it ends.
    function openUnder(button: Item) {
        menu.fill()
        const start = Direction.place(button.width - menu.width, 0, button.width)
        const place = button.mapToItem(menu.parent, start, button.height + 6)
        menu.openAt(place.x, place.y)
    }

    function fill() {
        entries.clear()
        if (menu.canPlay) {
            entries.addItem("next", qsTr("Play next"))
            entries.addItem("queue", qsTr("Add to queue"))
        }
        menu.sorts.forEach((name, index) =>
            entries.addItem("sort-" + index, name, menu.tickIf(index === menu.sort), false, index === 0))
        entries.addItem("list", qsTr("List"), menu.tickIf(menu.layout === "list"), false, true)
        entries.addItem("compact", qsTr("Compact list"), menu.tickIf(menu.layout === "compact"))
        entries.addItem("grid", qsTr("Grid"), menu.tickIf(menu.layout === "grid"))
        menu.extras.forEach((extra, index) =>
            entries.addItem(extra.id, extra.label, "", extra.danger, index === 0))
    }

    function tickIf(chosen: bool): string {
        return chosen ? "check" : ""
    }

    function choose(itemId: string) {
        if (itemId === "next") {
            menu.playNextRequested()
        } else if (itemId === "queue") {
            menu.queueRequested()
        } else if (itemId.startsWith("sort-")) {
            menu.sortChosen(Number(itemId.slice("sort-".length)))
        } else if (["list", "compact", "grid"].includes(itemId)) {
            menu.showAs(itemId)
        } else {
            menu.extraChosen(itemId)
        }
    }

    function showAs(layout: string) {
        if (layout !== "grid")
            App.collection.compact = layout === "compact"
        App.settings.trackView = layout === "grid" ? "grid" : "list"
    }

    items: MenuItemListModel {
        id: entries
    }
    onTriggered: itemId => menu.choose(itemId)
}
