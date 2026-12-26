import QtQuick
import LastMusicPlayer

// The logo an addon gives itself, or a drawing picked by its name while it
// has none. The plate behind it has the card's colour, so nothing shows
// through a logo with clear parts.
Rectangle {
    id: logo

    property alias source: art.source
    property alias addonName: art.artworkId

    radius: AddonsStyle.cardRadius
    color: Theme.surface

    ArtTile {
        id: art

        anchors.fill: parent
        radius: logo.radius
    }
}
