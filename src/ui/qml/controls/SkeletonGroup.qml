import QtQuick
import LastMusicPlayer

// Loading placeholders that belong together, under one sweep. They fade in
// slowly, so an answer that comes at once shows none of them. What takes
// their place stands where they stood: a page that is loading ends the page
// cascade, which would hide the new rows first and raise them one by one.
Item {
    id: group

    // The colour of what the blocks lie on (SkeletonSweep).
    property alias bandColor: sweep.bandColor
    // False on glass, which has no one colour for the sweep.
    property alias swept: sweep.visible
    // False where no page is loading: for cards that are here and only wait
    // to be built, and beside the page.
    property bool loading: true
    default property alias blocks: content.data

    function endCascade() {
        App.cascade.finish()
    }

    function appear() {
        if (!group.visible)
            return
        // Deferred: a new page starts its cascade after telling this one to load.
        if (group.loading)
            Qt.callLater(group.endCascade)
        if (!Motion.reduced)
            fadeIn.restart()
    }

    // Something else is here now. An answer that came at once has let none be seen.
    function leave() {
        if (group.opacity > 0.5)
            LoadingArt.notePlaceholdersLeft()
    }

    Component.onCompleted: group.appear()
    Component.onDestruction: group.leave()
    onVisibleChanged: {
        if (group.visible)
            group.appear()
        else
            group.leave()
    }

    Item {
        id: content

        anchors.fill: parent
    }

    SkeletonSweep {
        id: sweep

        anchors.fill: parent
    }

    NumberAnimation {
        id: fadeIn

        target: group
        property: "opacity"
        from: 0
        to: 1
        duration: Motion.skeletonFade
        easing: Motion.easeIn
    }
}
