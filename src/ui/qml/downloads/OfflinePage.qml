pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// Library's Downloads page (App.offline; the reference's views/offline.ts): the songs kept on
// this PC, or their albums, artists or playlists as cards, each opening as a page of its own.
// Songs still on their way stand in a strip above the songs. While the connection is down a
// notice says downloaded songs still play.
RetainedPage {
    id: page

    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane
    readonly property bool groupOpen: App.offline.groupTitle !== ""
    readonly property bool songTab: App.offline.tab === "songs"
    readonly property string emptyTabIcon: {
        if (App.offline.findText !== "")
            return "browse"
        switch (App.offline.tab) {
        case "albums": return "nav-album"
        case "artists": return "nav-microphone"
        case "playlists": return "nav-playlists"
        default: return "nav-download"
        }
    }

    onVisitStarted: App.offline.refresh()

    // What stands over the songs and the cards alike, inside their margins.
    component Top: Column {
        topPadding: Theme.pageBarHeight + 30

        ConnectionNotice {
            width: parent.width
            visible: App.connectivity.offline
        }

        Item { width: 1; height: 18; visible: App.connectivity.offline }

        PendingStrip {
            width: parent.width
            visible: App.offline.pendingShown && page.songTab
        }

        Item { width: 1; height: 20; visible: App.offline.pendingShown && page.songTab }

        RowLayout {
            width: parent.width
            visible: page.songTab && App.offline.songs.count > 0
            spacing: 10

            PlayPill {
                onClicked: App.offline.play()
            }

            RoundAction {
                iconName: "shuffle"
                toolTip: qsTr("Shuffle")
                Accessible.name: qsTr("Shuffle")
                onClicked: App.offline.shuffle()
            }

            AppText {
                Layout.leftMargin: 6
                Layout.fillWidth: true
                text: Direction.parts(App.offline.summary)
                font: Theme.collectionInfo
                color: Theme.fgSecondary
                elide: Text.ElideRight
            }

            RoundAction {
                id: moreButton

                iconName: "more"
                toolTip: qsTr("More options")
                Accessible.name: qsTr("More options")
                onClicked: page.openRemoveAll(moreButton)
            }
        }

        Item { width: 1; height: 14; visible: page.songTab && App.offline.songs.count > 0 }

        // A list with nothing to show.
        EmptyState {
            width: parent.width
            visible: App.offline.emptyTabText !== ""
            iconName: page.emptyTabIcon
            text: App.offline.emptyTabText
        }

        EmptyState {
            width: parent.width
            visible: !App.offline.hasDownloads && !App.offline.pendingShown
            iconName: "download"
            title: qsTr("No songs are downloaded on this PC")
            text: qsTr("Use Download on any song, album or playlist, and it will be here, even with no internet.")
        }
    }

    // openRemoveAllMenu: "Remove all downloads", then, since that is hard
    // to undo on a slow line, one more item that says how many songs go.
    property point removeAllAt
    property bool removeAllConfirming: false

    function openRemoveAll(button: Item) {
        const place = button.mapToItem(page, Direction.place(0, 0, button.width), button.height + 4)
        page.removeAllAt = Qt.point(place.x, place.y)
        page.removeAllConfirming = false
        removeItems.clear()
        removeItems.addItem("remove-all", qsTr("Remove all downloads"), "trash", true)
        removeMenu.openAt(place.x, place.y)
    }

    function confirmRemoveAll() {
        const count = App.offline.downloadedCount
        page.removeAllConfirming = true
        removeItems.clear()
        removeItems.addItem("confirm", qsTr("Remove all %n song(s) from this PC", "", count), "trash", true)
        removeMenu.openAt(page.removeAllAt.x, page.removeAllAt.y)
    }

    // The list that shows: the songs, a tab's cards, or an opened card's songs.
    readonly property Flickable currentView: page.groupOpen ? (group.item as DownloadedGroup)?.view ?? null
        : App.offline.showsCards ? cardsView : songs

    // The page scrolls itself; Back returns its list to where it was.
    ScrollMemory {
        retainedPage: page
        target: page.currentView
    }

    Item {
        id: lists

        anchors.fill: parent
        visible: !page.groupOpen

        ListView {
            id: songs

            x: Direction.place(page.gutter, width, parent.width)
            width: parent.width - page.gutter - page.rightGutter
            height: parent.height
            visible: page.songTab
            displayMarginBeginning: Theme.titleBarHeight
            preferredHighlightBegin: Theme.pageBarHeight
            preferredHighlightEnd: height
            highlightRangeMode: ListView.ApplyRange
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            keyNavigationEnabled: true
            currentIndex: -1
            bottomMargin: 60
            model: App.offline.songs

            header: Top { width: songs.width }

            delegate: SongLine {
                id: line

                required property int index

                width: songs.width
                marksDownloads: false
                onClicked: App.offline.playRow(line.index)
                onLikeRequested: App.offline.likeRow(line.index)
                onMenuRequested: (at, fromKeyboard) => page.openSongMenu(line, line.index, at, fromKeyboard)
            }

            AppScrollBar.vertical: AppScrollBar {
                parent: lists
                x: Direction.place(lists.width - width, width, lists.width)
                height: lists.height
                laneTopMargin: Theme.pageBarHeight
                visible: songs.visible && size < 1
            }

            WheelScroll { flickable: songs }
        }

        CardGrid {
            id: cardsView

            x: Direction.place(page.gutter, width, parent.width)
            width: parent.width - page.gutter - page.rightGutter
            height: parent.height
            visible: App.offline.showsCards
            bottomMargin: 32
            scrollBarHost: lists
            scrollLaneTopMargin: Theme.pageBarHeight
            clip: false
            displayMarginBeginning: Theme.titleBarHeight
            preferredHighlightBegin: Theme.pageBarHeight
            preferredHighlightEnd: height
            highlightRangeMode: GridView.ApplyRange
            model: App.offline.cards

            header: Top { width: cardsView.width }

            delegate: CollectionCard {
                id: card

                required property int index

                width: cardsView.cardWidth
                onClicked: App.offline.openCard(card.index)
                onMenuRequested: (at, fromKeyboard) => page.openCardMenu(card, card.index, at, fromKeyboard)
            }
        }
    }

    function openSongMenu(from: Item, row: int, at: point, fromKeyboard: bool) {
        App.offline.prepareSongMenu(row)
        menus.open(from, at.x, at.y, fromKeyboard)
    }

    function openCardMenu(from: Item, row: int, at: point, fromKeyboard: bool) {
        if (!App.offline.prepareCardMenu(row))
            return
        const place = from.mapToItem(page, at.x, at.y)
        cardMenu.openAt(place.x, place.y)
        cardMenu.keyboardActive = fromKeyboard
    }

    ActionMenu {
        id: cardMenu

        items: App.offline.cardMenu
        onTriggered: itemId => App.offline.triggerCardMenu(itemId)
    }

    // An opened card: a page like Library's collections have.
    Loader {
        id: group

        anchors.fill: parent
        active: page.groupOpen
        sourceComponent: DownloadedGroup {
            id: opened

            onMenuRequested: (row, at, fromKeyboard) => page.openSongMenu(opened, row, at, fromKeyboard)
        }
    }

    MenuItemListModel {
        id: removeItems
    }

    ActionMenu {
        id: removeMenu

        items: removeItems
        onTriggered: itemId => {
            if (itemId === "remove-all")
                Qt.callLater(page.confirmRemoveAll)
            else if (itemId === "confirm")
                App.offline.removeAll()
        }
    }

    TrackMenus {
        id: menus
    }
}
