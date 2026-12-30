pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The row Home starts with: "Jump back in" as wide as two cards, the generated mixes, and
// a card that leads to all of them.
Shelf {
    id: row

    // The silk rests while the row is out of view.
    property bool moving: true

    // Where a menu opens, in the coordinates of `item`.
    signal songMenuRequested(Item item, point at)
    signal mixMenuRequested(int index, Item item, point at)

    cardsInView: width >= 1500 ? 6 : width >= 1040 ? 5 : width >= 700 ? 4 : width >= 520 ? 3 : 2
    coverHeight: Math.round(Math.max(300, Math.min(width * 0.34, 400)))
    cardHeight: coverHeight
    model: App.home.mixes

    leadCards: App.home.hasHero ? 2 : 0
    leadCard: HomeHeroCard {
        moving: row.moving
        onMenuRequested: (item, at) => row.songMenuRequested(item, at)
    }

    delegate: MixCard {
        id: mix

        required property int index
        required property bool empty
        required label
        required title
        required subtitle

        width: row.cardWidth
        height: row.cardHeight
        titleSize: width < 200 ? 22 : 26
        inset: width < 200 ? 16 : 18
        moving: row.moving
        enabled: !mix.empty
        opacity: mix.empty ? 0.72 : 1
        Accessible.name: qsTr("Play %1").arg(mix.label === "" ? mix.title : mix.title + ", " + mix.label)
        onClicked: App.home.playMix(mix.index)
        onMenuRequested: at => row.mixMenuRequested(mix.index, mix, at)
    }

    lastCard: SeeAllCard {
        text: qsTr("See all mixes")
        onClicked: App.home.seeAll("mixes")
    }
}
