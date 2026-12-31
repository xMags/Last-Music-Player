pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The row Home starts with: "Jump back in", the generated mixes, and a card that
// leads to all of them, each as large as the next.
Shelf {
    id: row

    // The silk rests while the row is out of view.
    property bool moving: true

    // Where a menu opens, in the coordinates of `item`.
    signal songMenuRequested(Item item, point at)
    signal mixMenuRequested(int index, Item item, point at)

    readonly property LeadCardSizes sizes: LeadCardSizes {
        width: row.width
        spacing: row.cardSpacing
    }

    cardsInView: sizes.inView
    coverHeight: sizes.cardHeight
    cardHeight: coverHeight
    model: App.home.mixes

    leadCards: App.home.hasHero ? 1 : 0
    leadCard: JumpBackInCard {
        titleSize: row.sizes.songTitleSize
        inset: row.sizes.inset
        moving: row.moving
        onSongMenuRequested: (item, at) => row.songMenuRequested(item, at)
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
        titleSize: row.sizes.titleSize
        inset: row.sizes.inset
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
