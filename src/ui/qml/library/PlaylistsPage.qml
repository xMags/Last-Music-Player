pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The user's playlists, then the generated mixes on their moving silk; from Home's "See all"
// the mixes alone.
LibraryScroller {
    id: page

    // On show; the silk rests while it is not.
    property bool moving: true

    Column {
        width: parent.width
        visible: !App.library.onlyMixes && App.library.playlists.count > 0

        LibraryHeading {
            width: parent.width
            first: true
            text: qsTr("Your playlists")
        }

        CardRows {
            id: playlists

            width: parent.width
            minimumCardWidth: 165
            spacing: 22
            rowSpacing: 26
            model: App.library.playlists

            delegate: LibraryCover {
                id: cover

                width: playlists.cardWidth
                onMenuRequested: (at, fromKeyboard) => cardMenu.openFor(cover, at, fromKeyboard, cover.kind, cover.key,
                                                                        cover.title)
            }
        }
    }

    Column {
        width: parent.width
        visible: App.library.mixes.count > 0

        LibraryHeading {
            width: parent.width
            visible: !App.library.onlyMixes
            first: App.library.playlists.count === 0
            text: qsTr("Made for you")
        }

        CardRows {
            id: mixes

            width: parent.width
            minimumCardWidth: 232
            model: App.library.mixes

            delegate: MixCard {
                id: mix

                required property int index
                required property string kind
                required property string key
                required title
                required subtitle
                required label

                width: mixes.cardWidth
                moving: page.moving
                onClicked: App.library.openCard("mixes", mix.index)
                onMenuRequested: at => cardMenu.openFor(mix, at, false, mix.kind, mix.key, mix.title)
            }
        }
    }

    LibraryNote {
        width: parent.width
        visible: App.library.mixes.count === 0 && (App.library.onlyMixes || App.library.playlists.count === 0)
        whenEmpty: qsTr("Mixes show here once you have played some music.")
    }

    LibraryCardMenu {
        id: cardMenu

        parent: page
    }
}
