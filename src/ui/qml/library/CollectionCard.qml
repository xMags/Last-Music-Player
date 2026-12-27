import QtQuick
import LastMusicPlayer

// A card of a CollectionCardModel: its cover or the placeholder for it, a round
// one for an artist.
Card {
    required property string kind
    required title
    required subtitle
    required artworkUrl
    required artworkId
    required round

    // Only the Library's own artist cards centre their text.
    centred: kind === "artist"
    // Every playlist, mix, album and genre card has the collection menu;
    // artists have their own.
    hasMenu: kind !== "artist" && kind !== "catalog"
}
