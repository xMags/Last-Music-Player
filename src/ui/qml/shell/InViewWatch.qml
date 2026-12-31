pragma ComponentBehavior: Bound

import QtQuick

// Whether `target`, grown by `margin` above and below, overlaps the visible
// part of the Flickable it scrolls in (the page's). A page gives a section
// opacity 0 while it is out of view: the renderer then skips the whole
// subtree, where a clip does not, while the section keeps its size, its
// place, its focus and its accessibility. Without an enclosing Flickable the
// target counts as in view.
QtObject {
    id: watch

    required property Item target
    // How far outside the visible part the target still counts as in view:
    // past its cards' shadows, the hover zoom and the page's enter rise.
    property real margin: 160

    // The scrolling view, found once.
    property Flickable viewport: null

    readonly property bool inView: overlaps(0, target.height)
    // It starts under the visible part: its size moves nothing one can see.
    readonly property bool below: viewport !== null && top >= viewport.contentY + viewport.height + margin

    // Map the section once per layout change. Its rows share that position
    // while the viewport scrolls, even when the section is taller than a page.
    readonly property real top: {
        if (!watch.viewport)
            return 0
        const layout = watch.viewport.height + watch.viewport.contentHeight + watch.target.y + watch.target.height
        return layout >= 0 ? watch.target.mapToItem(watch.viewport.contentItem, 0, 0).y : 0
    }

    function overlaps(offset: real, height: real): bool {
        if (!watch.viewport)
            return true
        const y = watch.top + offset - watch.viewport.contentY
        return y + height > -watch.margin && y < watch.viewport.height + watch.margin
    }

    Component.onCompleted: {
        for (let up = watch.target.parent; up; up = up.parent) {
            if (up instanceof Flickable) {
                watch.viewport = up as Flickable
                return
            }
        }
    }
}
