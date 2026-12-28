import QtQuick
import LastMusicPlayer

// The menu of a podcast's card (App.podcastMenu).
Item {
    id: menus

    function open(podcasts: CatalogCardModel, index: int, card: Item, at: point, fromKeyboard: bool) {
        if (!App.podcastMenu.prepare(podcasts, index))
            return
        const place = card.mapToItem(menus, at)
        menu.openAt(place.x, place.y)
        menu.keyboardActive = fromKeyboard
    }

    anchors.fill: parent

    ActionMenu {
        id: menu

        items: App.podcastMenu.menu
        onTriggered: itemId => App.podcastMenu.trigger(itemId)
    }
}
