import QtQuick
import LastMusicPlayer

// What PageBar shows of a page. It belongs in the page's own header, at the
// end of its title and buttons: once it has scrolled away the bar has them too.
Item {
    id: heading

    // The page's own Back, if it has one. The bar comes as soon as it leaves; without one,
    // once the title has.
    property Item backLink: null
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

    readonly property bool barNeeded: heading.backLink !== null ? heading.topOf(heading.backLink) < 0 : heading.passed
    readonly property bool passed: heading.topOf(heading) < (heading.backLink !== null ? Theme.pageBarHeight : 0)

    // How far a bar that comes with the scrolling has come (PictureBar), from 0 to 1: it is
    // there once the heading's buttons, just above it, have gone up to where the bar lies.
    readonly property real arrival:
        Math.max(0, Math.min(1, (arrivalStart - heading.topOf(heading)) / arrivalLength))
    readonly property int arrivalStart: 90
    readonly property int arrivalLength: 40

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

    // Glides back to the page's top. From far down it starts nearer, as the pages between
    // would only rush past.
    function scrollToTop() {
        const view = scrolled.viewport
        if (view === null)
            return

        view.cancelFlick()
        const top = view.originY - view.topMargin
        const start = Math.min(view.contentY, top + 2 * view.height)
        view.contentY = Motion.reduced ? top : start
        if (Motion.reduced)
            return

        toTop.lowest = start
        toTop.from = start
        toTop.to = top
        toTop.start()
    }

    NumberAnimation {
        id: toTop

        // The furthest up it has come; anything lower is the user scrolling.
        property real lowest: 0

        target: scrolled.viewport
        property: "contentY"
        duration: Motion.page
        easing: Motion.water
    }

    Connections {
        target: toTop.running ? scrolled.viewport : null

        function onContentYChanged() {
            const place = scrolled.viewport.contentY
            if (place > toTop.lowest + 1)
                toTop.stop()
            toTop.lowest = Math.min(toTop.lowest, place)
        }

        function onMovementStarted() {
            toTop.stop()
        }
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
