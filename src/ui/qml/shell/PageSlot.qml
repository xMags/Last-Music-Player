import QtQuick
import LastMusicPlayer

// One instance per main destination. Loading by URL keeps its dependencies
// out of the first window load. Detail pages have their own short-lived loader.
Loader {
    id: slot

    required property bool selected
    property bool discardOnLeave: false

    active: false
    visible: selected

    function invalidate() {
        // An account change can come from a control on the current page.
        // Let that action finish and discard the page when it is left.
        if (selected)
            discardOnLeave = true
        else
            active = false
    }

    onLoaded: (item as RetainedPage).current = selected

    onSelectedChanged: {
        if (selected) {
            active = true
        } else {
            focus = false
        }

        const page = item as RetainedPage
        if (page)
            page.current = selected
        if (!selected && discardOnLeave) {
            discardOnLeave = false
            active = false
        }
    }
}
