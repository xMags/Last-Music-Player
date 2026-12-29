import QtQuick
import LastMusicPlayer

// Keeps how far a page's own list is scrolled in its history entry when the
// page is left and, when the page is returned to with Back, scrolls the
// list there again.
// For pages that scroll themselves (PageHost.scrollsItself), whose list the
// content scroller cannot see. The offset is measured from the top of the
// list's header, so a header of any height restores to the same place.
// A list that loads in pages restores as far as its loaded rows reach.
// The page stays the same object when the route that follows uses the same
// page (one playlist, then another), so it restores on every route change,
// not only when it is made.
Item {
    id: memory

    // The list or grid; it may change (a new tab), and only the first one a
    // returned-to route shows is scrolled back.
    property Flickable target: null
    property RetainedPage retainedPage: null
    property bool restored: false
    readonly property bool visiting: !retainedPage || retainedPage.current

    onVisitingChanged: {
        restored = false
        if (visiting)
            restore()
    }

    function restore() {
        if (!memory.visiting || memory.restored || memory.target === null)
            return
        memory.restored = true
        if (!App.navigator.returning && !memory.retainedPage)
            return
        const offset = App.navigator.returning ? App.navigator.returnScrollOffset : 0
        // Once the list has its rows (and the view its final target).
        Qt.callLater(() => {
            const view = memory.target
            if (!memory.visiting || view === null)
                return
            const furthest = Math.max(0, view.contentHeight + view.topMargin + view.bottomMargin - view.height)
            view.contentY = view.originY - view.topMargin + Math.min(offset, furthest)
        })
    }

    onTargetChanged: memory.restore()
    Component.onCompleted: memory.restore()

    Connections {
        target: App.navigator

        function onCurrentChanged() {
            // A second history entry can open the same page without hiding it.
            memory.restored = false
            memory.restore()
        }
    }

    // The place is kept once, as the page is left (not on every move): a
    // list on its way out still moves, and by then the history's current
    // entry is the next page's.
    Connections {
        target: App.navigator

        function onLeaving() {
            const view = memory.target
            if (memory.visiting && view !== null)
                App.navigator.setCurrentScrollOffset(view.contentY - view.originY + view.topMargin)
        }
    }
}
