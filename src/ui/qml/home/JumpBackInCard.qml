pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The last song played, as a card of the mixes' size beside them: its cover on silk in the
// cover's colours. Pressing the card plays the song; Radio is in the menu.
PictureCard {
    id: card

    // On show; the silk rests while it is not.
    property bool moving: true

    // Where the song's menu opens, in the coordinates of `item`.
    signal songMenuRequested(Item item, point at)

    label: qsTr("Jump back in")
    title: App.home.heroName
    subtitle: [App.home.heroVersion, App.home.heroArtist].filter(part => part !== "").join(" · ")
    shaded: false
    hasMenu: true
    Accessible.name: qsTr("Play %1 by %2").arg(App.home.heroTitle).arg(App.home.heroArtist)
    onClicked: App.home.playHero()
    onMenuRequested: at => {
        App.home.prepareHeroMenu()
        card.songMenuRequested(card, at)
    }

    CoverShades {
        id: cover

        source: App.home.heroArtworkUrl
        standIn: Theme.placeholderArt(App.home.heroArtworkId, false)
    }

    picture: SilkPicture {
        id: silk

        look: cover.silk
        moving: card.moving

        HeroArt {
            x: Direction.place(card.inset, width, silk.width)
            y: card.inset
            // Leaves the menu's button its place beside it.
            width: Math.min(silk.height * 0.38, silk.width - 2 * card.inset - more.width - 8)
            height: width
        }
    }

    HeroMoreButton {
        id: more

        x: Direction.place(card.width - width - card.inset, width, card.width)
        y: card.inset
        z: 1
        implicitHeight: 32
        opacity: card.contentItem.opacity
        onMenuRequested: (item, at) => card.songMenuRequested(item, at)
    }
}
