pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The cover on the "Jump back in" card: it fills the card's top corner and melts into the
// silk beside it and under it.
ArtTile {
    id: cover

    // The card's own corners.
    required property real cardRadius

    height: width
    radius: 0
    source: App.home.heroArtworkUrl
    artworkId: App.home.heroArtworkId
    successive: true

    layer.enabled: true
    layer.smooth: true
    layer.effect: ShaderEffect {
        // Read by the shader, by name.
        readonly property real side: cover.width
        readonly property real cornerRadius: cover.cardRadius
        readonly property real isMirrored: Direction.mirrored ? 1 : 0

        fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/meltcover.frag.qsb"
    }
}
