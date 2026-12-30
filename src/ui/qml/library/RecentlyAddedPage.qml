pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The newest albums by when they were added.
LibraryScroller {
    id: page

    // The group on top, which needs no space above it.
    readonly property int firstShown: App.library.recentGroups.findIndex(group => group.cards.count > 0)

    Repeater {
        model: App.library.recentGroups

        Column {
            id: group

            required property int index
            required property var modelData
            readonly property CollectionCardModel cards: modelData.cards

            width: parent.width
            visible: cards.count > 0

            LibraryHeading {
                width: parent.width
                first: group.index === page.firstShown
                text: group.modelData.title
            }

            CardRows {
                id: covers

                width: parent.width
                minimumCardWidth: 165
                spacing: 22
                rowSpacing: 26
                model: group.cards

                delegate: LibraryCover {
                    id: cover

                    width: covers.cardWidth
                    onMenuRequested: (at, fromKeyboard) => cardMenu.openFor(cover, at, fromKeyboard, cover.kind,
                                                                            cover.key, cover.title)
                }
            }
        }
    }

    LibraryNote {
        width: parent.width
        visible: App.library.recentCount === 0
        whenEmpty: qsTr("Albums you add show here, the newest first.")
    }

    LibraryCardMenu {
        id: cardMenu

        parent: page
    }
}
