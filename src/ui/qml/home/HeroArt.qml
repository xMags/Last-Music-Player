import QtQuick
import LastMusicPlayer

// The cover on the "Jump back in" card.
ArtTile {
    radius: 10
    shadow: true
    shadowLayers: Theme.shadowHeroArt
    source: App.home.heroArtworkUrl
    artworkId: App.home.heroArtworkId
    successive: true
}
