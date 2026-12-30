import QtQuick
import LastMusicPlayer

// The menus of a page with catalogue cards: a song's card has the song menu, an album's,
// a playlist's or an artist's the card menu (App.catalogItemMenu).
TrackMenus {
    id: menus

    // Opens the menu of the card at `row` of `cards`, at `at` of `card`.
    function openCard(cards: CatalogCardModel, row: int, card: Item, at: point, fromKeyboard: bool) {
        if (App.trackMenu.prepareCard(cards, row))
            menus.open(card, at.x, at.y, fromKeyboard)
        else if (App.catalogItemMenu.prepare(cards, row))
            menus.openItem(card, at, fromKeyboard)
    }

    // Opens the card menu once App.catalogItemMenu is filled.
    function openItem(card: Item, at: point, fromKeyboard: bool) {
        const place = card.mapToItem(menus, at.x, at.y)
        itemMenu.openAt(place.x, place.y)
        itemMenu.keyboardActive = fromKeyboard
    }

    ActionMenu {
        id: itemMenu

        items: App.catalogItemMenu.menu
        onTriggered: itemId => App.catalogItemMenu.trigger(itemId)
    }
}
