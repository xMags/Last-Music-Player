pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// Home (views/home.ts renderFeed): its title, then each section App.home
// lists, "Jump back in" with the mixes first. In Account mode they follow
// the service's layout and hold the catalogue's shelves and chart rows. An empty
// library shows an empty state with "Choose music folder". The page scrolls
// in the content panel.
RetainedPage {
    id: page

    readonly property real gutter: Theme.contentGutter
    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane

    implicitHeight: content.implicitHeight + 24

    // Browse with an empty search field and the caret in it.
    function openSearch() {
        App.search.query = ""
        App.navigator.openView(Route.Browse)
        Qt.callLater(() => App.search.requestFocus())
    }

    onVisitStarted: App.home.open()
    onVisitEnded: App.home.leave()
    Component.onDestruction: {
        if (current)
            App.home.leave()
    }

    Column {
        id: content

        x: Direction.place(page.gutter, width, page.width)
        width: page.width - (page.gutter + page.rightGutter)
        spacing: 0

        Column {
            width: parent.width
            topPadding: 14
            bottomPadding: 20

            AppText {
                width: parent.width
                text: heading.title
                font: Theme.homeHeading
                lineHeight: Theme.lineHeightHomeHeading
                lineHeightMode: Text.FixedHeight
                color: Theme.fg
            }

            PageHeading {
                id: heading

                title: qsTr("Home")
            }
        }

        EmptyState {
            width: parent.width
            visible: App.home.empty
            iconName: "music-note"
            title: qsTr("Your library is empty")
            text: qsTr("Choose the folder your music is in, and Home fills with your songs and mixes.")
            actionText: qsTr("Choose music folder")
            onActionClicked: App.librarySettings.changeFolder()
        }

        Repeater {
            model: App.home.sections

            HomeSection {
                width: content.width
                page: page
                stage: stage
                menus: menus
                cardMenu: cardMenu
                itemMenu: itemMenu
                onSearchRequested: page.openSearch()
            }
        }
    }

    // Builds the shelves' cards one section per turn, in page order.
    StagedBuild {
        id: stage
    }

    ActionMenu {
        id: itemMenu

        items: App.catalogItemMenu.menu
        onTriggered: itemId => App.catalogItemMenu.trigger(itemId)
    }

    ActionMenu {
        id: cardMenu

        items: App.home.cardMenu
        onTriggered: itemId => App.home.triggerCardMenu(itemId)
    }

    TrackMenus {
        id: menus
    }
}
