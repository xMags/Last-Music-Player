pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The catalogue's album, playlist, chart and shelf pages (App.catalogPage;
// views/catalog.ts): a picture and one row of buttons on albums, playlists and
// charts, or a plain heading, then the songs in the saved List or Grid layout,
// or the cards of a list of albums, playlists or artists. The page of one mood, genre or
// decade has a picture too: the mood's moving scene, or the object of its tile. Charts and
// the long shelves load more as the end comes near. The page fills the panel and scrolls itself;
// Back returns to where it was.
Item {
    id: page

    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    readonly property CatalogPageViewModel model: App.catalogPage
    // The list that shows: releases as rows, cards, or songs.
    property Flickable currentView: page.releaseRows ? releaseTable.view
                                                     : page.model.showsCards ? cardsView : songs.view
    // The page is on its way, and placeholders stand for its list.
    readonly property bool pending: page.model.loading && page.model.error === ""
    // The songs are, or will be, in the saved List or Grid layout; so are
    // releases.
    readonly property bool hasLayouts: page.pending ? page.model.expected === "song" || page.model.expected === "album"
                                                    : page.model.tracks.count > 0 || page.model.releaseList
    readonly property bool isTile: page.model.tileKind !== ""
    // Albums, playlists, charts and tiles show their picture; the other lists have none.
    readonly property bool pictured: page.model.kind !== "shelf" || page.isTile
    // The songs above a genre's playlists.
    readonly property bool hasGenreSongs: page.model.showsCards
        && (page.model.genreSongs.pending || page.model.genreSongs.topSongs.count > 0)
    readonly property int barHeight: page.pictured ? picture.barHeight : Theme.pageBarHeight
    // How far down its picture a page's head goes. A tile's is lower, but the list below it
    // stays clear of the object; a scene may go on behind the list.
    function pictureShare(bare: bool): real {
        if (!page.isTile)
            return 0.92
        if (!bare)
            return 0.74
        return page.model.tileKind === "mood" ? 0.52 : 0.64
    }

    // The save button a press that saves came from, until the page shows the
    // album saved; then the save motion starts there.
    property Item celebrateFrom: null

    Connections {
        target: page.model

        function onChanged() {
            if (page.celebrateFrom === null || page.model.saving)
                return
            if (page.model.saved)
                App.effects.collectionSaved(page.celebrateFrom)
            page.celebrateFrom = null
        }
    }

    ScrollMemory {
        target: page.currentView
    }

    PictureGround {
        id: picture

        anchors.fill: parent
        visible: page.pictured
        viewHeight: page.height
        scrolled: page.currentView !== null ? songs.offsetOf(page.currentView) : 0
        album: page.model.kind === "album"
        artworkUrl: page.model.artworkUrl
        artworkId: page.model.artworkId
        coverStyle: page.model.tileKind === "mood" ? "scene" : "image"
        mood: page.model.tileObject
        tint: page.model.tileColour
        pending: page.pending && !page.isTile
    }

    Component {
        id: top

        Column {
            id: head

            width: parent ? parent.width : 0
            // .catalog-page: padding-top 2px. No spacing: the first song
            // starts where the first placeholder stood.
            topPadding: page.pictured ? 0 : 2

            // A shelf or an artist's section (renderCatalogShelf,
            // renderArtistSection): below the bar's Back a plain view header with the
            // eyebrow, the title and what it holds, Play and Shuffle at its
            // foot on the right; no cover.
            Column {
                visible: !page.pictured
                width: parent.width

                Item { width: 1; height: 16 }

                // .view-header: padding 18px 0 22px, the actions at the bottom.
                RowLayout {
                    width: parent.width
                    spacing: 16

                    Column {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignBottom
                        topPadding: 18
                        bottomPadding: 22

                        SkeletonLine {
                            width: parent.width
                            visible: page.pending && page.model.eyebrow === ""
                            bottomPadding: 4
                            font: Theme.eyebrow
                            barWidth: 96
                        }

                        AppText {
                            anchors.left: parent.left
                            visible: page.model.eyebrow !== ""
                            bottomPadding: 4
                            text: page.model.eyebrow
                            font: Theme.eyebrow
                            color: Theme.fgSecondary
                        }

                        SkeletonLine {
                            width: parent.width
                            visible: page.pending && page.model.title === ""
                            font: Theme.viewTitle
                            barWidth: 260
                            strong: true
                        }

                        AppText {
                            width: parent.width
                            visible: page.model.title !== ""
                            text: page.model.title
                            font: Theme.viewTitle
                            color: Theme.fg
                            elide: Text.ElideRight

                            PageHeading {
                                anchors.bottom: parent.bottom
                                hasBack: true
                                title: page.model.title
                                info: page.model.info
                                canPlay: page.model.tracks.count > 0
                                onBackClicked: App.navigator.back()
                                onPlayClicked: page.model.play()
                            }
                        }

                        // .h-sub: 13px tertiary, 6px under.
                        SkeletonLine {
                            width: parent.width
                            visible: page.pending && page.model.info === ""
                            topPadding: 6
                            font: Theme.viewSubtitle
                            barWidth: 140
                        }

                        AppText {
                            anchors.left: parent.left
                            visible: page.model.info !== ""
                            topPadding: 6
                            text: Direction.parts(page.model.info)
                            font: Theme.viewSubtitle
                            color: Theme.fgTertiary
                        }
                    }

                    Row {
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: 22
                        visible: page.pending && page.model.expected === "song"
                        spacing: 10

                        Repeater {
                            model: [92, 40]

                            Skeleton {
                                required property int modelData

                                width: modelData
                                height: 40
                                radius: 20
                                sweep: true
                            }
                        }
                    }

                    Row {
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: 22
                        visible: page.model.tracks.count > 0
                        spacing: 10

                        PlayPill {
                            onClicked: page.model.play()
                        }

                        RoundAction {
                            iconName: "shuffle"
                            toolTip: qsTr("Shuffle")
                            Accessible.name: qsTr("Shuffle")
                            onClicked: page.model.shuffle()
                        }
                    }
                }

                // .track-view-toolbar: the kinds of uploads that were found, and
                // the List / Grid switch on the right.
                RowLayout {
                    visible: page.hasLayouts || kinds.count > 0
                    width: parent.width

                    Row {
                        // Keeps the kinds clear of the list below them.
                        topPadding: 2
                        bottomPadding: kinds.count > 0 ? 16 : 0
                        spacing: 8

                        Repeater {
                            id: kinds

                            model: page.model.uploadKinds

                            Chip {
                                required property int index
                                required property string modelData

                                text: modelData
                                selected: index === page.model.uploadKindIndex
                                Accessible.role: Accessible.RadioButton
                                Accessible.checked: selected
                                onClicked: page.model.showUploadKind(index)
                            }
                        }
                    }

                    Item { Layout.fillWidth: true }

                    ViewSwitch {
                        Layout.alignment: Qt.AlignTop
                        visible: page.hasLayouts
                    }
                }
            }

            PictureHeader {
                readonly property bool hasSongs: page.model.tracks.count > 0 || page.model.findText !== ""

                width: parent.width
                visible: page.pictured
                ground: picture
                bare: page.isTile && page.model.showsCards && !page.hasGenreSongs
                pictureShare: page.pictureShare(bare)
                kind: page.model.eyebrow
                title: page.model.title
                description: page.model.description
                byline: page.model.byline
                info: page.model.finding ? qsTr("Finding the album…") : page.model.info
                pending: page.pending || page.model.genreSongs.pending
                canPlay: page.model.showsCards ? page.model.genreSongs.topSongs.count > 0 : hasSongs
                showSave: page.model.canSave
                saved: page.model.saved
                saveBusy: page.model.saving
                showFind: page.model.canArrange
                findText: page.model.findText
                findPlaceholder: qsTr("Find in this list")
                showShare: App.share.available && page.model.canShare
                downloads: App.capabilities.downloadSongs && page.model.canShare ? page.model.tracks : null
                showMenu: !page.model.showsCards && hasSongs
                onBackClicked: App.navigator.back()
                onPlayClicked: page.model.play()
                onShuffleClicked: page.model.shuffle()
                onSaveClicked: button => {
                    page.celebrateFrom = page.model.saved ? null : button
                    page.model.toggleSave()
                }
                onFindCommitted: text => page.model.findText = text
                onShareClicked: page.model.share()
                onDownloadClicked: page.model.download()
                onMenuClicked: button => songsMenu.openUnder(button)
            }

            Item {
                width: 1
                height: 30
                visible: page.pictured
            }

            Loader {
                width: parent.width
                active: head.visible && page.hasGenreSongs
                visible: active
                sourceComponent: genreSongs
            }

            SectionHeader {
                id: playlistsHeading

                width: parent.width
                visible: page.isTile && page.model.showsCards && page.model.error === ""
                title: qsTr("Playlists")
            }

            Item {
                width: 1
                height: 12
                visible: playlistsHeading.visible
            }

            AppText {
                width: parent.width
                visible: page.model.findText !== "" && page.model.tracks.count === 0
                text: qsTr("No songs match “%1”").arg(page.model.findText.trim())
                font: Theme.body
                color: picture.look.quiet
                wrapMode: Text.Wrap
            }

            Loader {
                width: parent.width
                active: page.pending
                visible: active
                sourceComponent: {
                    if (!page.hasLayouts || App.settings.trackView !== "list")
                        return pendingCards
                    return page.pictured ? pendingSongs : pendingRows
                }
            }

            ErrorState {
                width: parent.width
                visible: page.model.error !== ""
                title: page.model.error
                onActionClicked: page.model.retry()
            }
        }
    }

    Component {
        id: genreSongs

        TopSongs {
            artist: page.model.genreSongs
            pending: page.model.genreSongs.pending
            look: picture.look
            opensAll: !pending
            namesArtists: true
            bottomPadding: 34
            onAllRequested: page.model.genreSongs.openAll()
            onMenuRequested: (row, at, fromKeyboard) => menus.open(row, at.x, at.y, fromKeyboard)
        }
    }

    // The placeholders: the rows and cards of the list to come, at its sizes.
    Component {
        id: pendingRows

        SkeletonRows {
            readonly property bool releases: page.model.expected === "album"

            rows: 10
            heading: true
            albumTitle: releases ? releaseTable.albumHeading : ""
            timeTitle: releases ? releaseTable.timeHeading : ""
        }
    }

    Component {
        id: pendingSongs

        SkeletonSongs {
            bandColor: picture.look.ground
            numbered: picture.album
            compact: App.collection.compact
        }
    }

    Component {
        id: pendingCards

        SkeletonGrid {
            rowCount: 3
            round: page.model.expected === "artist"
            rowGap: page.model.expected === "song" ? 24 : cardsView.rowGap
        }
    }

    Component {
        id: others

        OtherAlbums {
            width: parent ? parent.width : 0
            byArtist: page.model.moreByArtist
            alike: page.model.moreLikeThis
        }
    }

    TrackListView {
        id: songs

        anchors.fill: parent
        topInset: page.barHeight
        ground: page.pictured ? picture : null
        numbered: picture.album
        albumArtist: page.model.byline
        compact: App.collection.compact
        visible: !page.model.showsCards
        model: page.model.tracks
        grid: App.settings.trackView !== "list"
        sidePadding: page.gutter
        rightSidePadding: page.rightGutter
        header: top
        footer: page.model.kind === "album" ? others : null
        onActivated: row => page.model.playRow(row)
        onMenuRequested: (row, at, fromKeyboard) => {
            page.model.prepareSongMenu(row)
            menus.open(songs, at.x, at.y, fromKeyboard)
        }
    }

    Connections {
        target: songs.view
        enabled: !page.model.showsCards

        function onAtYEndChanged() {
            if (songs.view.atYEnd && page.model.pagingState === "idle")
                page.model.loadMore()
        }
    }

    // Releases in the List view: rows that open each release. Set in
    // updateReleaseRows, not by binding, so the view on show can hand its
    // offset to the other one before the switch.
    property bool releaseRows: false

    Component.onCompleted: page.updateReleaseRows(false)

    // `carry`: the List / Grid switch was pressed, so the other view opens
    // as far down as this one was and the header stays where it was. A new
    // page keeps each view's own start.
    function updateReleaseRows(carry: bool) {
        const rows = page.model.releaseList && App.settings.trackView === "list"
        if (rows === page.releaseRows)
            return
        const from = page.currentView
        const offset = from !== null ? from.contentY - from.originY + from.topMargin : 0
        page.releaseRows = rows
        if (!carry)
            return
        if (rows)
            releaseTable.startAt(offset)
        else
            cardsPlace.start(offset)
    }

    Connections {
        target: App.settings

        function onPreferencesChanged() {
            page.updateReleaseRows(true)
        }
    }

    Connections {
        target: page.model

        function onChanged() {
            page.updateReleaseRows(false)
        }
    }

    // The cards' counterpart of TrackListView.startAt.
    StartPlace {
        id: cardsPlace

        flickable: cardsView
    }

    // A new route on this page opens the cards at the top, held there while
    // the header fills, as TrackListView does; Back leaves it to
    // ScrollMemory.
    Connections {
        target: App.navigator

        function onCurrentChanged() {
            if (App.navigator.returning)
                cardsPlace.release()
            else
                cardsPlace.start(0)
        }
    }

    TrackListView {
        id: releaseTable

        anchors.fill: parent
        topInset: Theme.pageBarHeight
        visible: page.releaseRows
        model: page.model.releases
        grid: false
        likes: false
        moreButtons: true
        albumHeading: qsTr("RELEASED")
        timeHeading: qsTr("SONGS")
        sidePadding: page.gutter
        rightSidePadding: page.rightGutter
        header: page.releaseRows ? top : null
        onActivated: row => page.model.openCard(row)
        onMenuRequested: (row, at, fromKeyboard) => page.openItemMenu(row, releaseTable.mapToItem(page, at.x, at.y), fromKeyboard)
    }

    // A single's menu waiting for its one song (lookUpCardSong): the row and
    // where the menu opens.
    property var pendingSongMenu: null

    // openCatalogItemMenu for a card or release row. A single on an artist's
    // Singles & EPs page gets its song's menu once its one song is known.
    function openItemMenu(row: int, at: point, fromKeyboard: bool) {
        if (page.model.lookUpCardSong(row)) {
            page.pendingSongMenu = { row: row, x: at.x, y: at.y, keyboard: fromKeyboard }
            return
        }
        menus.openCard(page.model.cards, row, page, at, fromKeyboard)
    }

    Connections {
        target: page.model

        function onCardSongLooked(row: int, song: bool) {
            const pending = page.pendingSongMenu
            if (!pending || pending.row !== row)
                return
            page.pendingSongMenu = null
            if (song)
                menus.open(page, pending.x, pending.y, pending.keyboard)
            else
                menus.openCard(page.model.cards, row, page, Qt.point(pending.x, pending.y), pending.keyboard)
        }
    }

    Connections {
        target: releaseTable.view
        enabled: page.releaseRows

        function onAtYEndChanged() {
            if (releaseTable.view.atYEnd && page.model.pagingState === "idle")
                page.model.loadMore()
        }
    }

    GridView {
        id: cardsView

        anchors.fill: parent
        anchors.leftMargin: page.gutter
        anchors.rightMargin: page.rightGutter - 20
        visible: page.model.showsCards && !page.releaseRows
        // Cards go on a little above the view, where the page's bar still blurs them.
        displayMarginBeginning: Theme.titleBarHeight
        // The header keeps the page's width, not the grid's wider one.
        header: Loader {
            width: cardsView.innerWidth
            sourceComponent: top
        }
        // Each cell holds a card and the gaps after it, so the grid is 20px
        // wider than the page to take the last column's.
        readonly property int minimumCardWidth: CardSizes.leastWidth(innerWidth)
        readonly property int rowGap: 28
        readonly property real innerWidth: cardsView.width - 20
        readonly property int columns: Math.max(1, Math.floor(cardsView.width / (minimumCardWidth + 20)))
        readonly property real cardWidth: (cardsView.innerWidth - (cardsView.columns - 1) * 20) / cardsView.columns
        cellWidth: cardsView.cardWidth + 20
        cellHeight: cardsView.cardWidth + 12 + 22 + 18 + rowGap
        model: page.model.cards
        onAtYEndChanged: {
            if (cardsView.atYEnd && page.model.pagingState === "idle")
                page.model.loadMore()
        }

        // In the page's scroll lane at its right edge, clear of the panel's
        // rounded top corner, as the songs' and release rows' bar is, so it
        // stays put when the view switches.
        AppScrollBar.vertical: AppScrollBar {
            parent: page
            x: Direction.place(page.width - width, width, page.width)
            height: page.height
            laneTopMargin: page.barHeight
            // The page still shows when the cards do not.
            visible: cardsView.visible && size < 1
            onPressedChanged: {
                if (pressed)
                    cardsPlace.release()
            }
        }

        delegate: Item {
            id: cell

            required property int index
            required property string title
            required property string subtitle
            required property url artworkUrl
            required property string artworkId
            required property bool round

            width: GridView.view.cellWidth
            height: GridView.view.cellHeight

            Card {
                anchors.left: parent.left
                width: cardsView.cardWidth
                title: cell.title
                subtitle: cell.subtitle
                artworkUrl: cell.artworkUrl
                artworkId: cell.artworkId
                round: cell.round
                hasMenu: true
                onClicked: App.catalogPage.openCard(cell.index)
                onMenuRequested: (at, fromKeyboard) => page.openItemMenu(cell.index, mapToItem(page, at.x, at.y), fromKeyboard)
            }
        }

        footer: Item {
            width: cardsView.innerWidth
            height: 64

            AppText {
                anchors.centerIn: parent
                visible: App.catalogPage.pagingState === "loading" || App.catalogPage.pagingState === "failed"
                text: App.catalogPage.pagingState === "failed" ? qsTr("Could not load more. Scroll to try again.")
                                                               : qsTr("Loading more…")
                font: Theme.stateText
                color: Theme.fgSecondary
            }
        }

        WheelScroll {
            flickable: cardsView
            onScrolled: cardsPlace.release()
        }
    }

    SongsMenu {
        id: songsMenu

        sorts: page.model.sorts
        sort: page.model.sort
        onPlayNextRequested: page.model.playNextAll()
        onQueueRequested: page.model.addAllToQueue()
        onSortChosen: index => page.model.sort = index
    }

    CardMenus {
        id: menus
    }
}
