import QtQuick
import LastMusicPlayer

// An artist, an album, a playlist or a podcast that a search found.
CollectionCard {
    id: card

    required property int index
    // Which of the results it is in (SearchViewModel::openCard).
    required property string group
    required property FoundMenus menus

    onClicked: App.search.openCard(group, index)
    onMenuRequested: (at, fromKeyboard) => menus.openFound(group, index, card, at, fromKeyboard)
}
