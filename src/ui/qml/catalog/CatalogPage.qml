pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The catalogue's album, playlist, chart and shelf pages (App.catalogPage;
// views/catalog.ts): the collection header, Save to library on albums and
// playlists, then the songs in the saved List or Grid layout, or the cards of
// a list of albums, playlists or artists. Charts and the long shelves load
// more as the end comes near. The page fills the panel and scrolls itself;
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

    Component {
        id: top

        Column {
            width: parent ? parent.width : 0
            // .catalog-page: padding-top 2px. No spacing: the first song
            // starts where the first placeholder stood.
            topPadding: 2

            // A shelf or an artist's section (renderCatalogShelf,
            // renderArtistSection): Back, then a plain view header with the
            // eyebrow, the title and what it holds, Play and Shuffle at its
            // foot on the right; no cover.
            Column {
                visible: page.model.kind === "shelf"
                width: parent.width

                // .catalog-back: margin 16px 0 22px.
                Item { width: 1; height: 16 }

                BackLink {
                    id: back

                    anchors.left: parent.left
                    onClicked: App.navigator.back()
                }

                Item { width: 1; height: 22 }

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
                                backLink: back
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

            CollectionHeader {
                visible: page.model.kind !== "shelf"
                width: parent.width
                backLabel: qsTr("Back")
                eyebrow: page.model.eyebrow
                title: page.model.title
                description: page.model.description
                byline: page.model.byline
                info: page.model.finding ? qsTr("Finding the album…") : page.model.info
                canPlay: !page.model.showsCards && page.model.tracks.count > 0
                // "More options for <title>": Play next, Add to queue,
                // Download, then Share (catalog.ts openDetailMenu).
                showMenu: !page.model.showsCards
                onMenuClicked: at => {
                    detailItems.clear()
                    detailItems.addItem("next", qsTr("Play next"), "play-next")
                    detailItems.addItem("queue", qsTr("Add to queue"), "queue-add")
                    if (App.capabilities.downloadSongs && page.model.canShare)
                        detailItems.addItem("download", qsTr("Download"), "download", false, true)
                    if (App.share.available && page.model.canShare)
                        detailItems.addItem("share", qsTr("Share"), "share", false, true)
                    const place = mapToItem(page, at.x, at.y)
                    detailMenu.openAt(Direction.mirrored ? place.x + 20 : place.x - 20, place.y + 4)
                }
                showViewSwitch: !page.model.showsCards
                coverStyle: "image"
                artworkUrl: page.model.artworkUrl
                artworkId: page.model.artworkId
                pending: page.pending
                onBackClicked: App.navigator.back()
                onPlayClicked: page.model.play()
                onShuffleClicked: page.model.shuffle()
                showShare: App.share.available && page.model.canShare
                onShareClicked: page.model.share()
                showDownload: App.capabilities.downloadSongs && page.model.canShare
                onDownloadClicked: page.model.download()
                showSave: page.model.canSave
                saved: page.model.saved
                saveBusy: page.model.saving
                onSaveClicked: button => {
                    page.celebrateFrom = page.model.saved ? null : button
                    page.model.toggleSave()
                }
            }

            Loader {
                width: parent.width
                active: page.pending
                visible: active
                sourceComponent: page.hasLayouts && App.settings.trackView === "list" ? pendingRows : pendingCards
            }

            ErrorState {
                width: parent.width
                visible: page.model.error !== ""
                title: page.model.error
                onActionClicked: page.model.retry()
            }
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
        id: pendingCards

        SkeletonGrid {
            readonly property bool songs: page.model.expected === "song"

            rowCount: 3
            round: page.model.expected === "artist"
            minimumCardWidth: songs ? 160 : cardsView.minimumCardWidth
            rowGap: songs ? 24 : cardsView.rowGap
        }
    }

    TrackListView {
        id: songs

        anchors.fill: parent
        topInset: Theme.pageBarHeight
        visible: !page.model.showsCards
        model: page.model.tracks
        grid: App.settings.trackView !== "list"
        sidePadding: page.gutter
        rightSidePadding: page.rightGutter
        header: top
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
        page.openReleaseMenu(row, at, fromKeyboard)
    }

    function openReleaseMenu(row: int, at: point, fromKeyboard: bool) {
        if (!App.catalogItemMenu.prepare(page.model.cards, row))
            return
        itemMenu.openAt(at.x, at.y)
        itemMenu.keyboardActive = fromKeyboard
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
                page.openReleaseMenu(row, Qt.point(pending.x, pending.y), pending.keyboard)
        }
    }

    ActionMenu {
        id: itemMenu

        items: App.catalogItemMenu.menu
        onTriggered: itemId => App.catalogItemMenu.trigger(itemId)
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
        // .catalog-grid: repeat(auto-fill, minmax(150px, 1fr)), gap 28px 20px.
        // Each cell holds a card and the gaps after it, so the grid is 20px
        // wider than the page to take the last column's.
        readonly property int minimumCardWidth: 150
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
            laneTopMargin: Theme.pageBarHeight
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

    MenuItemListModel {
        id: detailItems
    }

    ActionMenu {
        id: detailMenu

        items: detailItems
        onTriggered: itemId => {
            if (itemId === "next")
                page.model.playNextAll()
            else if (itemId === "queue")
                page.model.addAllToQueue()
            else if (itemId === "download")
                page.model.download()
            else if (itemId === "share")
                page.model.share()
        }
    }

    TrackMenus {
        id: menus
    }
}
