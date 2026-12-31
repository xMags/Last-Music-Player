import QtQuick
import LastMusicPlayer

// The menus of a search's results: what was found online has the catalogue's, the library's
// own the library's.
CardMenus {
    id: menus

    // For the card at `row` of `group` ("artists", "albums", "playlists" or "podcasts").
    function openFound(group: string, row: int, card: CollectionCard, at: point, fromKeyboard: bool) {
        const online = App.search.onlineCard(group, row)
        if (online === null)
            libraryMenu.openFor(card, at, fromKeyboard, card.kind, card.key, card.title)
        else if (group === "podcasts")
            podcastMenus.open(online, 0, card, at, fromKeyboard)
        else
            menus.openCard(online, 0, card, at, fromKeyboard)
    }

    function openTop(card: Item, at: point, fromKeyboard: bool) {
        if (App.search.prepareTopSongMenu()) {
            menus.open(card, at.x, at.y, fromKeyboard)
            return
        }
        const online = App.search.onlineTopCard()
        if (online === null)
            libraryMenu.openFor(card, at, fromKeyboard, App.search.topKind, App.search.topKey, App.search.topTitle)
        else
            menus.openCard(online, 0, card, at, fromKeyboard)
    }

    PodcastMenus {
        id: podcastMenus
    }

    LibraryCardMenu {
        id: libraryMenu
    }
}
