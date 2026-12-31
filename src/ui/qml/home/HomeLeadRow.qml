pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The row Home starts with: "Jump back in", the generated mixes, and a card that
// leads to all of them, each as large as the next.
Shelf {
    id: row

    // The silk rests while the row is out of view.
    property bool moving: true

    readonly property bool narrowCards: cardWidth < 200
    readonly property int cardTitleSize: narrowCards ? 22 : 26
    // A song's name can be much longer than a mix's: smaller, two lines hold more of it.
    readonly property int songTitleSize: App.home.heroName.length > 18 ? 19 : cardTitleSize
    readonly property int cardInset: narrowCards ? 16 : 18

    // Where a menu opens, in the coordinates of `item`.
    signal songMenuRequested(Item item, point at)
    signal mixMenuRequested(int index, Item item, point at)

    cardsInView: {
        if (width >= 1950)
            return 6
        if (width >= 1400)
            return 5
        if (width >= 1000)
            return 4
        return width >= 640 ? 3 : 2
    }
    // Four by three, standing, but never so low that the words reach the cover.
    coverHeight: Math.round(Math.max(290, cardWidth * 4 / 3))
    cardHeight: coverHeight
    model: App.home.mixes

    leadCards: App.home.hasHero ? 1 : 0
    leadCard: JumpBackInCard {
        titleSize: row.songTitleSize
        inset: row.cardInset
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
        titleSize: row.cardTitleSize
        inset: row.cardInset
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
