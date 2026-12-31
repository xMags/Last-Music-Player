pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The Library's artists in a list, the chosen one with every saved song beside it. With an
// account the list is the account service's, in pages.
LibraryPart {
    id: page

    // On show: the account's list is read again each time.
    property bool current: true

    view: people
    readonly property bool narrow: width < 720
    readonly property bool fromAccount: App.accountArtists.active
    readonly property CollectionCardModel artists: fromAccount ? App.accountArtists.artists : App.library.artists
    // The artist whose menu is open.
    property int menuRow: -1

    function choose(row: int) {
        App.libraryArtist.choose(page.artists.keyAt(row), page.fromAccount ? App.accountArtists.publicIdAt(row) : "")
    }

    // Someone is always chosen while the list has anyone.
    function keepChoice() {
        if (page.artists.rowOf(App.libraryArtist.key) < 0)
            page.choose(0)
    }

    function openPage(row: int) {
        if (page.fromAccount)
            App.accountArtists.openCard(row)
        else
            App.library.openCard("artists", row)
    }

    function openMenu(from: Item, at: point, row: int, fromKeyboard: bool) {
        page.choose(row)
        if (!App.library.prepareArtistMenu(App.libraryArtist.key, App.libraryArtist.followed))
            return
        page.menuRow = row
        const place = from.mapToItem(page, at.x, at.y)
        artistMenu.openAt(place.x, place.y)
        artistMenu.keyboardActive = fromKeyboard
    }

    readonly property bool showsAccount: current && fromAccount
    onShowsAccountChanged: {
        if (showsAccount)
            App.accountArtists.reload()
    }

    onCurrentChanged: Qt.callLater(page.keepChoice)
    onArtistsChanged: Qt.callLater(page.keepChoice)
    Component.onCompleted: {
        Qt.callLater(page.keepChoice)
        if (page.showsAccount)
            App.accountArtists.reload()
    }

    Item {
        id: side

        x: Direction.place(0, width, page.width)
        width: page.narrow ? 190 : 232
        height: page.height
        visible: page.artists.count > 0

        ListView {
            id: people

            // The scroll bar has its lane beside the names.
            x: Direction.place(8, width, parent.width)
            width: parent.width - 8 - 14
            height: parent.height
            topMargin: page.topInset + 8
            bottomMargin: 8
            displayMarginBeginning: page.marginUnderBar
            preferredHighlightBegin: page.topInset
            preferredHighlightEnd: height
            highlightRangeMode: ListView.ApplyRange
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: true
            keyNavigationEnabled: true
            currentIndex: -1
            model: page.artists
            onCountChanged: Qt.callLater(page.keepChoice)

            delegate: ArtistRow {
                id: person

                width: people.width
                chosen: person.key === App.libraryArtist.key
                onClicked: page.choose(person.index)
                onDoubleClicked: page.openPage(person.index)
                onMenuRequested: (at, fromKeyboard) => page.openMenu(person, at, person.index, fromKeyboard)
            }

            footer: Column {
                width: people.width
                visible: page.fromAccount
                height: visible ? implicitHeight : 0
                topPadding: 10
                spacing: 10

                AppText {
                    width: parent.width
                    visible: App.accountArtists.status !== ""
                    text: App.accountArtists.status
                    font: Theme.collectionInfo
                    color: Theme.fgSecondary
                    wrapMode: Text.Wrap
                }

                AppButton {
                    width: parent.width
                    visible: App.accountArtists.hasMore
                    enabled: !App.accountArtists.loading
                    text: App.accountArtists.loading ? qsTr("Loading more artists...") : qsTr("Load more")
                    onClicked: App.accountArtists.loadMore()
                }
            }

            AppScrollBar.vertical: AppScrollBar {
                parent: side
                x: Direction.place(side.width - width, width, side.width)
                height: side.height
                laneTopMargin: page.topInset
                visible: size < 1
            }

            WheelScroll { flickable: people }
        }

        Rectangle {
            x: Direction.place(side.width - 1, width, side.width)
            y: page.topInset
            width: 1
            height: parent.height - y
            color: Theme.stroke
        }
    }

    LibraryArtistPane {
        id: pane

        x: Direction.place(side.width, width, page.width)
        width: page.width - side.width
        height: page.height
        topInset: page.topInset
        marginUnderBar: page.marginUnderBar
        visible: page.artists.count > 0 && App.libraryArtist.key !== ""
        onPageRequested: page.openPage(page.artists.rowOf(App.libraryArtist.key))
        onMenuRequested: button => page.openMenu(button, Qt.point(0, button.height + 4),
                                                 page.artists.rowOf(App.libraryArtist.key), false)
    }

    LibraryNote {
        x: Direction.place(Theme.contentGutter, width, page.width)
        y: page.topInset + 30
        width: page.width - 2 * Theme.contentGutter - Theme.contentScrollLane
        visible: page.artists.count === 0 && !(page.fromAccount && App.accountArtists.loading)
        text: page.fromAccount ? (App.accountArtists.status !== "" ? App.accountArtists.status
                                                                   : qsTr("No artists match this view."))
            : App.library.findText !== "" ? qsTr("Nothing here matches your search.") : whenEmpty
        kindIcon: "nav-microphone"
        whenEmpty: qsTr("The artists of your songs show here.")
    }

    ActionMenu {
        id: artistMenu

        items: App.library.cardMenu
        onTriggered: itemId => {
            if (itemId === "follow")
                App.libraryArtist.toggleFollow()
            else if (itemId === "details")
                page.openPage(page.menuRow)
            else
                App.library.triggerCardMenu(itemId)
        }
    }
}
