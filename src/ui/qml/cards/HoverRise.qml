import QtQuick
import LastMusicPlayer

// Lifts a card a little while it is pointed at. It moves what the card shows and never the
// card itself: one that moved away from the pointer at its edge would flicker.
Translate {
    id: rise

    property bool lifted: false
    readonly property int reach: 4

    y: rise.lifted && !Motion.reduced ? -rise.reach : 0

    Behavior on y {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.hoverLift; easing: Motion.ease }
    }
}
