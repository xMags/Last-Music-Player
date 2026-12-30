pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The "Jump back in" card for the last song played, on silk in its cover's colours,
// for a Home without mixes. Its words stand beside the cover, on a narrow page below it.
Item {
    id: card

    property bool moving: true

    readonly property int inset: 24
    readonly property bool wide: width >= 2 * height

    // Where the song's menu opens, in the coordinates of `item`.
    signal menuRequested(Item item, point at)

    // The cover's shadow stays on the card.
    clip: true

    // A different song: the cover and words fade in as the silk takes on its colours.
    readonly property string songKey: App.home.heroTitle + "\n" + App.home.heroArtworkUrl
    property string shownKey: ""

    onSongKeyChanged: {
        const first = card.shownKey === ""
        card.shownKey = card.songKey
        if (!first && !Motion.reduced && card.visible)
            swap.restart()
    }

    NumberAnimation {
        id: swap

        target: content
        property: "opacity"
        from: 0
        to: 1
        duration: 450
        easing: Motion.ease
    }

    CoverShades {
        id: cover

        source: App.home.heroArtworkUrl
        standIn: Theme.placeholderArt(App.home.heroArtworkId, false)
    }

    SilkPicture {
        anchors.fill: parent
        look: cover.silk
        moving: card.moving
        foot: 0
        folds: card.wide ? 2 : 1
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: point => {
            App.home.prepareHeroMenu()
            card.menuRequested(card, point.position)
        }
    }

    Loader {
        id: content

        anchors.fill: parent
        anchors.margins: card.inset
        sourceComponent: card.wide ? besideCover : belowCover
    }

    Component {
        id: besideCover

        HeroBesideCover {
            onMenuRequested: (item, at) => card.menuRequested(item, at)
        }
    }

    Component {
        id: belowCover

        HeroBelowCover {
            onMenuRequested: (item, at) => card.menuRequested(item, at)
        }
    }
}
