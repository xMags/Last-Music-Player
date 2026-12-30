pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Browse (views/search.ts): the search bar at the top with its Ctrl+K hint.
// With no query: the recent searches as chips (the current app's) and the
// category tiles, four across. With no hits: why. With hits: the top result
// card and the first four songs side by side, the artists, albums and
// playlists as card rows, and every song in the saved List / Grid layout with
// a sort. What is still being looked for has placeholders where it will
// stand. The page scrolls in the content panel.
RetainedPage {
    id: page

    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane

    implicitHeight: content.implicitHeight + 24

    onVisitStarted: App.search.refreshLanding()

    Connections {
        target: App.search
        enabled: page.current

        function onFocusRequested(atEnd) {
            if (atEnd)
                search.focusAtEnd()
            else
                search.focusField()
        }
    }

    Column {
        id: content

        x: Direction.place(page.gutter, width, page.width)
        width: page.width - (page.gutter + page.rightGutter)
        spacing: 0

        // .search-bar: margin 16px auto 28px, at most 784px wide.
        Item { width: 1; height: 16 }

        SearchField {
            id: search

            width: Math.min(implicitWidth, parent.width)
            anchors.horizontalCenter: parent.horizontalCenter
            // Links only lead somewhere where they can be imported.
            placeholderText: {
                if (App.source.onlyThisPc)
                    return qsTr("Search the music on this PC")
                return App.capabilities.importFromLink ? qsTr("Search songs, artists, albums, links…")
                                                       : qsTr("Search songs, artists, albums…")
            }
            shortcutHint: qsTr("Ctrl + K")
            text: App.search.query
            onQueryEdited: query => App.search.query = query
            onSubmitted: App.search.searchNow()
        }

        Item { width: 1; height: 28 }

        // The landing: recent searches, then the category tiles.
        Column {
            width: parent.width
            visible: App.search.state === "landing"
            spacing: 0

            SearchSectionHead {
                width: parent.width
                visible: App.search.recentSearches.length > 0
                text: qsTr("RECENT SEARCHES")
                linkText: qsTr("Clear")
                onLinkClicked: App.search.clearRecents()
            }

            Flow {
                width: parent.width
                visible: App.search.recentSearches.length > 0
                spacing: 8
                bottomPadding: 26

                Repeater {
                    model: App.search.recentSearches

                    Chip {
                        id: chip

                        required property int index
                        required property string modelData

                        text: modelData
                        onClicked: App.search.useRecent(chip.index)

                        TapHandler {
                            acceptedButtons: Qt.MiddleButton
                            onTapped: App.search.removeRecent(chip.index)
                        }
                    }
                }
            }

            // .search-browse-landing: padding 10px 0 24px; no heading.
            Item { width: 1; height: 10 }

            // .search-minimum-hint: one character typed. 14px, the secondary
            // colour, margin 0 4px 14px.
            AppText {
                anchors.left: parent.left
                anchors.leftMargin: 4
                visible: App.search.query.trim().length === 1
                bottomPadding: 14
                text: qsTr("Type at least 2 characters to search.")
                font: Theme.body
                color: Theme.fgSecondary
            }

            Grid {
                id: categoryGrid

                width: parent.width
                columns: width < 660 ? 2 : 4
                spacing: 12

                Repeater {
                    model: App.search.categories

                    CategoryTile {
                        id: tile

                        required property int index

                        width: (content.width - 12 * (categoryGrid.columns - 1)) / categoryGrid.columns
                        onClicked: App.search.openCategory(tile.index)
                    }
                }
            }
        }

        // .search-desktop-status (views.css 123-134): no results, or the
        // search failed. Padded 72px 20px; a 40px accent icon, the title
        // 16px below it at 17px, the text 6px below (14px/1.4, at most
        // 360px), Retry 16px below.
        Column {
            width: parent.width
            visible: App.search.state === "empty" || App.search.state === "error"
            topPadding: 72
            bottomPadding: 72

            readonly property bool failed: App.search.state === "error"

            Icon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: parent.failed ? "alert" : "browse"
                size: 40
                color: Theme.accentColor
            }

            AppText {
                width: parent.width
                topPadding: 16
                horizontalAlignment: Text.AlignHCenter
                text: parent.failed ? qsTr("Search unavailable")
                                    : qsTr("No results for \"%1\"").arg(App.search.query.trim())
                font: Theme.stateTitle
                color: Theme.fg
                wrapMode: Text.Wrap
            }

            AppText {
                width: Math.min(360, parent.width - 40)
                anchors.horizontalCenter: parent.horizontalCenter
                topPadding: 6
                horizontalAlignment: Text.AlignHCenter
                text: parent.failed ? App.search.errorText
                                    : qsTr("Try another song, artist, album, or music link.")
                font: Theme.stateText
                color: Theme.fgSecondary
                wrapMode: Text.Wrap
            }

            Item {
                width: 1
                height: 16
                visible: parent.failed
            }

            AppButton {
                anchors.horizontalCenter: parent.horizontalCenter
                visible: parent.failed
                variant: AppButton.Accent
                text: qsTr("Retry")
                onClicked: App.search.searchNow()
            }
        }

        // The results, and the placeholders of those on their way.
        Column {
            width: parent.width
            visible: App.search.state === "results" || App.search.state === "searching"
            spacing: 26

            // grid-template-columns: auto minmax(0, 1fr); gap 32px. The top
            // result keeps its own width; the songs take the rest, or a row
            // of their own where that is too little to show their names.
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

                    SearchSectionHead {
                        width: parent.width
                        text: qsTr("TOP RESULT")
                    }

                    // Both columns end on the same line, whichever is taller.
                    SearchTopCard {
                        id: topCard

                        width: parent.width
                        height: topRow.stacked ? implicitHeight : Math.max(implicitHeight, topSongs.height)
                        onClicked: App.search.openTop()
                        onMenuRequested: (at, fromKeyboard) => page.openTopMenu(topCard, at, fromKeyboard)
                    }
                }

                Column {
                    width: topRow.stacked ? topRow.width : topRow.besideTop

                    SearchSectionHead {
                        width: parent.width
                        text: qsTr("SONGS")
                    }

                    SongTable {
                        id: topSongs

                        width: parent.width
                        model: App.search.topSongs
                        placeholders: App.search.songsPending ? App.search.topSongCount - App.search.topSongs.count : 0
                        list: "top"
                        menu: menus
                    }
                }
            }

            Repeater {
                model: [
                    { key: "artists", title: qsTr("ARTISTS"), cards: App.search.artists },
                    { key: "albums", title: qsTr("ALBUMS"), cards: App.search.albums },
                    { key: "playlists", title: qsTr("PLAYLISTS"), cards: App.search.playlists }
                ]
                delegate: cardRow
            }

            UploadsRow {
                id: uploadsRow

                width: parent.width
                visible: App.search.uploads.count > 0
                onCardMenuRequested: (row, card, at, fromKeyboard) =>
                    menus.openCard(App.search.uploads, row, card, at, fromKeyboard)
            }

            Repeater {
                model: [{ key: "podcasts", title: qsTr("PODCASTS"), cards: App.search.podcasts }]
                delegate: cardRow
            }

            Repeater {
                model: [
                    { key: "videos", title: qsTr("VIDEOS"), songs: App.search.videos },
                    { key: "stations", title: qsTr("LIVE RADIO"), songs: App.search.stations }
                ]

                Column {
                    id: extra

                    required property var modelData

                    width: content.width
                    visible: extra.modelData.songs.count > 0
                    opacity: extraInView.inView ? 1 : 0

                    InViewWatch {
                        id: extraInView

                        target: extra
                    }

                    SearchSectionHead {
                        width: parent.width
                        text: extra.modelData.title
                    }

                    SongTable {
                        width: parent.width
                        model: extra.modelData.songs
                        list: extra.modelData.key
                        menu: menus
                    }
                }
            }

            Column {
                id: allSongs

                width: parent.width
                visible: App.search.songs.count > 0
                opacity: allSongsInView.inView ? 1 : 0

                InViewWatch {
                    id: allSongsInView

                    target: allSongs
                }

                SearchSectionHead {
                    width: parent.width
                    text: qsTr("ALL SONGS")
                    count: App.search.songs.count
                }

                RowLayout {
                    width: parent.width

                    SegmentedControl {
                        compact: true
                        choices: [qsTr("List"), qsTr("Grid")]
                        currentIndex: App.settings.trackView === "list" ? 0 : 1
                        onActivated: index => App.settings.trackView = index === 0 ? "list" : "grid"
                    }

                    Item { Layout.fillWidth: true }

                    AppSelect {
                        Accessible.name: qsTr("Sort by")
                        model: App.search.songSorts
                        currentIndex: App.search.songSort
                        onActivated: index => App.search.songSort = index
                    }
                }

                Item { width: 1; height: 14 }

                SongTable {
                    width: parent.width
                    visible: App.settings.trackView === "list"
                    model: App.settings.trackView === "list" ? App.search.songs : null
                    list: "all"
                    menu: menus
                }

                CardRows {
                    id: songCards

                    width: parent.width
                    visible: App.settings.trackView !== "list"
                    model: App.settings.trackView !== "list" ? App.search.songs : null

                    delegate: TrackTile {
                        id: songTile

                        required property int index

                        width: songCards.cardWidth
                        // Every new card starts at y = 0 until the grid places it.
                        coverActive: songTile.visible && (songTile.index < songCards.columns || songTile.y > 0)
                            && allSongsInView.overlaps(songCards.y + songTile.y, songTile.height)
                        onClicked: App.search.playSong("all", songTile.index)
                        onMenuRequested: (at, fromKeyboard) => {
                            App.search.prepareSongMenu("all", songTile.index)
                            menus.open(songTile, at.x, at.y, fromKeyboard)
                        }
                    }
                }
            }
        }
    }

    // A row of cards the search found: an entry with its key, title and cards.
    Component {
        id: cardRow

        Column {
            id: row

            required property var modelData
            // "loading" or "failed" while there is nothing to show yet.
            readonly property string waiting: row.modelData.key === "albums" ? App.search.albumsState
                : row.modelData.key === "artists" ? App.search.artistsState : ""

            width: content.width
            visible: row.modelData.cards.count > 0 || row.waiting !== ""
            // Not drawn while it lies wholly outside the visible part of the page.
            opacity: rowInView.inView ? 1 : 0

            InViewWatch {
                id: rowInView

                target: row
            }

            SearchSectionHead {
                width: parent.width
                text: row.modelData.title
                count: row.waiting === "" ? row.modelData.cards.count : -1
            }

            Row {
                anchors.left: parent.left
                visible: row.waiting === "failed"
                spacing: 12

                AppText {
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("Albums aren't loading right now.")
                    font: Theme.body
                    color: Theme.fgSecondary
                }

                AppButton {
                    text: qsTr("Try again")
                    onClicked: App.search.retryAlbums()
                }
            }

            Shelf {
                id: shelf

                width: parent.width
                visible: row.waiting !== "failed"
                pending: row.waiting === "loading"
                skeletonRound: row.modelData.key === "artists"
                // CollectionCard centres only the Library's artists.
                skeletonCentred: false
                model: row.modelData.cards

                delegate: CollectionCard {
                    id: card

                    required property int index

                    width: shelf.cardWidth
                    onClicked: App.search.openCard(row.modelData.key, card.index)
                    onMenuRequested: (at, fromKeyboard) =>
                        page.openCardMenu(row.modelData.key, card.index, card, at, fromKeyboard)
                }
            }
        }
    }

    // A short song table (at most sixty rows): the rounded surface with rows,
    // and placeholders after them for the songs still to come.
    component SongTable: Rectangle {
        id: table

        property alias model: rows.model
        property int placeholders: 0
        readonly property int count: rows.count + table.placeholders
        property string list: ""
        // The page's song menu.
        required property TrackMenus menu

        height: column.implicitHeight
        radius: 12
        color: Theme.surface
        border.width: 1
        border.color: Theme.stroke

        InViewWatch {
            id: tableInView

            target: table
        }

        // The first and last rows round their own corners (TrackRow); a
        // clip here would cut to the square box and leave their fills and
        // the last divider poking past the rounded corners.
        Column {
            id: column

            width: parent.width

            Repeater {
                id: rows

                TrackRow {
                    id: songRow

                    required property int index

                    width: column.width
                    contentActive: songRow.visible && (songRow.index === 0 || songRow.y > 0)
                        && tableInView.overlaps(songRow.y, songRow.height)
                    roundTop: songRow.index === 0
                    roundBottom: songRow.index === table.count - 1
                    onClicked: App.search.playSong(table.list, songRow.index)
                    onLikeRequested: App.search.likeSong(table.list, songRow.index)
                    onMenuRequested: (at, fromKeyboard) => {
                        App.search.prepareSongMenu(table.list, songRow.index)
                        table.menu.open(songRow, at.x, at.y, fromKeyboard)
                    }
                }
            }

            SkeletonRowList {
                width: column.width
                visible: table.placeholders > 0
                rows: table.placeholders
            }
        }
    }

    // What was found online has the catalogue's menus, the library's own the library's.
    function openCardMenu(group: string, row: int, card: CollectionCard, at: point, fromKeyboard: bool) {
        const online = App.search.onlineCard(group, row)
        if (online === null)
            libraryMenu.openFor(card, at, fromKeyboard, card.kind, card.key, card.title)
        else if (group === "podcasts")
            podcastMenus.open(online, 0, card, at, fromKeyboard)
        else
            menus.openCard(online, 0, card, at, fromKeyboard)
    }

    function openTopMenu(card: Item, at: point, fromKeyboard: bool) {
        if (App.search.prepareTopSongMenu()) {
            menus.open(card, at.x, at.y, fromKeyboard)
            return
        }
        const online = App.search.onlineTopCard()
        if (online === null)
            libraryMenu.openFor(card, at, fromKeyboard, App.search.topKind, App.search.topKey, App.search.topTitle)
        else
            menus.openCard(online, 0, card, at, fromKeyboard)
    }

    CardMenus {
        id: menus
    }

    PodcastMenus {
        id: podcastMenus
    }

    LibraryCardMenu {
        id: libraryMenu

        parent: page
    }
}
