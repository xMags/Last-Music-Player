import QtQuick
import LastMusicPlayer

// The logo an addon gives itself, or a plug while it has none. The plate behind it has the card's
// colour, so nothing shows through a logo with clear parts. Both get their round corners
// together, or the plate would show as a rim round the logo.
RoundedClip {
    id: logo

    property alias source: art.source
    property alias addonName: art.artworkId

    radius: AddonsStyle.cardRadius

    Rectangle {
        anchors.fill: parent
        color: Theme.surface
    }

    ArtTile {
        id: art

        anchors.fill: parent
        standIn: "image://placeholder/spots/addon-plug"
        radius: 0
    }
}
