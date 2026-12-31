pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// What a search found, one tab at a time (App.search.tab). What is still being looked for
// has placeholders where it will stand.
Item {
    id: results

    readonly property string tab: App.search.tab

    implicitHeight: shown.implicitHeight

    Loader {
        id: shown

        width: parent.width
        sourceComponent: {
            switch (results.tab) {
            case "top": return topTab
            case "songs": return songsTab
            case "stations": return stationsTab
            case "uploads": return uploadsTab
            default: return cardsTab
            }
        }
    }

    function cardsOf(group: string): CollectionCardModel {
        switch (group) {
        case "artists": return App.search.artists
        case "albums": return App.search.albums
        case "playlists": return App.search.playlists
        default: return App.search.podcasts
        }
    }

    // "loading" or "failed" while there is nothing to show yet.
    function waitingFor(group: string): string {
        return group === "albums" ? App.search.albumsState : group === "artists" ? App.search.artistsState : ""
    }

    Component {
        id: topTab

        Column {
            id: top

            spacing: 34

            // The top result keeps its own width; the songs take the rest, or a row of their
            // own where that is too little to show their names.
            Grid {
                id: topRow

                readonly property bool hasTop: App.search.topKind !== "" || App.search.topPending
                readonly property real gap: hasTop ? 32 : 0
                readonly property real besideTop: width - gap - (hasTop ? topCard.implicitWidth : 0)
                readonly property bool stacked: hasTop && besideTop < 400

                width: parent.width
                columns: stacked ? 1 : 2
                columnSpacing: gap
                rowSpacing: 26
                visible: topSongs.count > 0 || hasTop

                Column {
                    width: topRow.stacked ? topRow.width : topCard.implicitWidth
                    visible: topRow.hasTop
                    spacing: 12

                    SectionHeader {
                        width: parent.width
                        height: songsHeader.height
                        title: qsTr("Top result")
                    }

                    // Both columns end on the same line, whichever is taller.
                    SearchTopCard {
                        id: topCard

                        width: parent.width
                        height: topRow.stacked ? implicitHeight : Math.max(implicitHeight, topSongs.height)
                        onClicked: App.search.openTop()
                        onMenuRequested: (at, fromKeyboard) => foundMenus.openTop(topCard, at, fromKeyboard)
                    }
                }

                Column {
                    width: topRow.stacked ? topRow.width : topRow.besideTop
                    visible: topSongs.count > 0
                    spacing: 12

                    SectionHeader {
                        id: songsHeader

                        width: parent.width
                        title: qsTr("Songs")
                        opensAll: App.search.songs.count > App.search.topSongs.count
                        onAllRequested: App.search.tab = "songs"
                    }

                    FoundSongs {
                        id: topSongs

                        width: parent.width
                        model: App.search.topSongs
                        placeholders: App.search.songsPending ? App.search.topSongCount - App.search.topSongs.count : 0
                        list: "top"
                        menu: foundMenus
                    }
                }
            }

            FoundShelf {
                width: top.width
                group: "artists"
                title: qsTr("Artists")
                cards: App.search.artists
                waiting: App.search.artistsState
                menus: foundMenus
            }

            FoundShelf {
                width: top.width
                group: "albums"
                title: qsTr("Albums")
                cards: App.search.albums
                waiting: App.search.albumsState
                menus: foundMenus
            }

            FoundShelf {
                width: top.width
                group: "playlists"
                title: qsTr("Playlists")
                cards: App.search.playlists
                menus: foundMenus
            }

            UploadsRow {
                width: top.width
                visible: App.search.uploads.count > 0
                onCardMenuRequested: (row, card, at, fromKeyboard) =>
                    foundMenus.openCard(App.search.uploads, row, card, at, fromKeyboard)
            }

            FoundShelf {
                width: top.width
                group: "podcasts"
                title: qsTr("Podcasts")
                cards: App.search.podcasts
                menus: foundMenus
            }

            Column {
                id: videos

                width: top.width
                visible: App.search.videos.count > 0
                opacity: videosInView.inView ? 1 : 0
                spacing: 12

                InViewWatch {
                    id: videosInView

                    target: videos
                }

                SectionHeader {
                    width: parent.width
                    title: qsTr("Videos")
                }

                FoundSongs {
                    width: parent.width
                    model: App.search.videos
                    list: "videos"
                    menu: foundMenus
                }
            }
        }
    }

    Component {
        id: songsTab

        Column {
            id: allSongs

            readonly property bool asList: App.settings.trackView === "list"

            spacing: 14

            RowLayout {
                width: parent.width
                spacing: 14

                SegmentedControl {
                    compact: true
                    choices: [qsTr("List"), qsTr("Grid")]
                    currentIndex: allSongs.asList ? 0 : 1
                    onActivated: index => App.settings.trackView = index === 0 ? "list" : "grid"
                }

                AppText {
                    Layout.fillWidth: true
                    text: qsTr("%n song(s)", "", App.search.songs.count)
                    font: Theme.collectionInfo
                    color: Theme.fgSecondary
                    elide: Text.ElideRight
                }

                AppSelect {
                    Accessible.name: qsTr("Sort by")
                    model: App.search.songSorts
                    currentIndex: App.search.songSort
                    onActivated: index => App.search.songSort = index
                }
            }

            FoundSongs {
                width: parent.width
                visible: allSongs.asList
                model: allSongs.asList ? App.search.songs : null
                placeholders: App.search.songsPending ? Math.max(0, App.search.topSongCount - App.search.songs.count) : 0
                list: "all"
                menu: foundMenus
            }

            CardRows {
                id: songCards

                width: parent.width
                visible: !allSongs.asList
                model: allSongs.asList ? null : App.search.songs

                delegate: TrackTile {
                    id: songTile

                    required property int index

                    width: songCards.cardWidth
                    // Every new card starts at y = 0 until the grid places it.
                    coverActive: songTile.visible && (songTile.index < songCards.columns || songTile.y > 0)
                        && songsInView.overlaps(songCards.y + songTile.y, songTile.height)
                    onClicked: App.search.playSong("all", songTile.index)
                    onMenuRequested: (at, fromKeyboard) => {
                        App.search.prepareSongMenu("all", songTile.index)
                        foundMenus.open(songTile, at.x, at.y, fromKeyboard)
                    }
                }
            }

            InViewWatch {
                id: songsInView

                target: allSongs
            }
        }
    }

    // Artists, albums, playlists or podcasts.
    Component {
        id: cardsTab

        Column {
            id: page

            readonly property string waiting: results.waitingFor(results.tab)

            AlbumsFailed {
                visible: page.waiting === "failed"
            }

            SkeletonGrid {
                width: parent.width
                visible: page.waiting === "loading"
                round: results.tab === "artists"
            }

            CardRows {
                id: cards

                width: parent.width
                rowSpacing: 24
                visible: page.waiting === ""
                model: results.cardsOf(results.tab)

                delegate: FoundCard {
                    group: results.tab
                    menus: foundMenus
                    width: cards.cardWidth
                }
            }
        }
    }

    Component {
        id: stationsTab

        FoundSongs {
            model: App.search.stations
            list: "stations"
            menu: foundMenus
        }
    }

    Component {
        id: uploadsTab

        Column {
            id: uploads

            spacing: 24

            CardRows {
                id: uploadCards

                width: parent.width
                rowSpacing: 24
                model: App.search.uploads

                delegate: UploadCard {
                    id: upload

                    width: uploadCards.cardWidth
                    onMenuRequested: (at, fromKeyboard) =>
                        foundMenus.openCard(App.search.uploads, upload.index, upload, at, fromKeyboard)
                }
            }

            AppButton {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: App.search.hasOtherUploads
                text: qsTr("See all")
                onClicked: App.search.openAllUploads()
            }
        }
    }

    FoundMenus {
        id: foundMenus
    }
}
