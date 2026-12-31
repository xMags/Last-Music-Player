import QtQuick

// Gives `target`, a section of a long page, the page's width. While the page is
// being resized a section below the visible part waits for the end of it, so that
// a step costs only the sections one can see. The ones above follow at once:
// their heights hold the visible ones in their place.
Item {
    id: settled

    required property Item target
    required property InViewWatch watch
    required property real pageWidth

    property bool follows: true

    visible: false

    onPageWidthChanged: {
        if (!settled.follows)
            settle.restart()
    }

    Binding {
        when: settled.follows
        target: settled.target
        property: "width"
        value: settled.pageWidth
        restoreMode: Binding.RestoreNone
    }

    Connections {
        target: settled.watch

        function onBelowChanged() {
            settled.follows = !settled.watch.below
        }
    }

    Timer {
        id: settle

        interval: 400
        onTriggered: {
            if (!settled.follows)
                settled.target.width = settled.pageWidth
        }
    }
}
