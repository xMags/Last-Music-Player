pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A generated mix's card: its name on moving silk, taller than it is wide.
PictureCard {
    id: card

    required property silkLook silk
    // On show; the silk rests while it is not.
    property bool moving: true

    height: Math.round(width * 4 / 3)
    picture: SilkPicture {
        look: card.silk
        moving: card.moving
    }
    titleSize: 26
    inset: 18
    shaded: false
    hasMenu: true

    function notePress(place: rect) {
        App.coverFlight.noteSilkPress(place, card.silk)
    }
}
