import QtQuick
import LastMusicPlayer

// What PageBar shows of a page with a Back link. It belongs in the page's own header, at the
// end of its title and buttons: once it has scrolled away the bar has them too.
Item {
    id: heading

    // The page's own Back. The bar comes as soon as it leaves.
    required property Item backLink
    property string title: ""
    property string info: ""
    property bool canPlay: false
    property bool playing: false
    property bool started: false

    // The cover before the title, as CollectionCover takes it.
    property bool hasCover: false
    property bool roundCover: false
    property string coverStyle: "image"
    property url artworkUrl
    property silkLook silk
    property string artworkId: ""
    property var collage: []

    readonly property bool backPassed: heading.topOf(heading.backLink) < 0
    readonly property bool passed: heading.topOf(heading) < Theme.pageBarHeight

    signal backClicked()
    signal playClicked()

    // Where `item` starts in the page's visible part. A binding reads it again as the page
    // scrolls or its layout changes.
    function topOf(item: Item): real {
        const view = scrolled.viewport
        if (view === null || view.contentHeight + view.height <= 0)
            return Infinity
        return item.mapToItem(view.contentItem, 0, 0).y - view.contentY
    }

    // A page may hold several headers and show one of them.
    function announce() {
        if (heading.visible)
            PageHeadings.current = heading
        else
            heading.withdraw()
    }

    function withdraw() {
        if (PageHeadings.current === heading)
            PageHeadings.current = null
    }

    Component.onCompleted: heading.announce()
    Component.onDestruction: heading.withdraw()
    onVisibleChanged: heading.announce()

    InViewWatch {
        id: scrolled

        target: heading
    }
}
