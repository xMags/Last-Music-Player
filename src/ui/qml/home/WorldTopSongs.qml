pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The world's top songs on Home: a few numbered rows on one surface.
Column {
    id: root

    required property string sectionKey
    required property string title
    required property TrackMenus menus

    spacing: 0

    SectionHeader {
        width: parent.width
        title: root.title
        linkText: qsTr("See all ›")
        onLinkClicked: App.home.seeAll(root.sectionKey)
    }

    Item { width: 1; height: 8 }

    Rectangle {
        width: parent.width
        height: songs.implicitHeight
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke

        // The first and last rows round their own corners (TrackRow).
        Column {
            id: songs

            width: parent.width

            Repeater {
                model: App.home.worldSongs

                TrackRow {
                    id: row

                    required property int index

                    width: songs.width
                    roundTop: row.index === 0
                    roundBottom: row.index === App.home.worldSongs.count - 1
                    onClicked: App.home.playSong(root.sectionKey, row.index)
                    onLikeRequested: App.home.likeSong(root.sectionKey, row.index)
                    onMenuRequested: (at, fromKeyboard) => {
                        App.home.prepareSongMenu(root.sectionKey, row.index)
                        root.menus.open(row, at.x, at.y, fromKeyboard)
                    }
                }
            }
        }
    }

    Item { width: 1; height: 32 }
}
