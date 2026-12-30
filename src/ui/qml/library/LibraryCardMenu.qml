import QtQuick
import LastMusicPlayer

// The menu of an album, a playlist or a mix on a Library page.
ActionMenu {
    id: menu

    items: App.library.cardMenu
    onTriggered: itemId => App.library.triggerCardMenu(itemId)

    // Opens at `at` of `card` for the collection it stands for.
    function openFor(card: Item, at: point, fromKeyboard: bool, kind: string, key: string, title: string) {
        App.library.prepareCollectionMenu(kind, key, title)
        const place = card.mapToItem(menu.parent, at.x, at.y)
        menu.openAt(place.x, place.y)
        menu.keyboardActive = fromKeyboard
    }
}
