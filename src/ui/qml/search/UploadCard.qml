import QtQuick
import LastMusicPlayer

// A remix or an upload that a search found (App.search.uploads).
Card {
    required property int index
    required title
    required subtitle
    required artworkUrl
    required artworkId
    required round

    centred: false
    // A remix names its maker at the end of its title; an artist's name is short.
    titleLines: App.search.uploads.leadsWithRound ? 1 : 2
    onClicked: App.search.openUpload(index)
}
