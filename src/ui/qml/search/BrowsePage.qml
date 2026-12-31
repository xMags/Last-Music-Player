import QtQuick
import LastMusicPlayer

// Browse: tiles to start from until something is searched for in the box over the page
// (SearchBar), then what was found, or why there is nothing. The page scrolls in the content
// panel.
RetainedPage {
    id: page

    // The right side also keeps the scrollbar lane (scrollbar-gutter: stable).
    readonly property real rightGutter: Theme.contentGutter + Theme.contentScrollLane

    implicitHeight: content.implicitHeight + 24

    onVisitStarted: App.search.refreshLanding()

    Column {
        id: content

        x: Direction.place(Theme.contentGutter, width, page.width)
        width: page.width - (Theme.contentGutter + page.rightGutter)
        topPadding: PageHeadings.searchBarHeight + 22

        BrowseLanding {
            width: parent.width
            visible: App.search.state === "landing"
        }

        SearchState {
            width: parent.width
            visible: failed || App.search.state === "empty"
        }

        SearchResults {
            width: parent.width
            visible: App.search.state === "results" || App.search.state === "searching"
        }
    }
}
