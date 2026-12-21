import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// The playing song's quality in the player bar (see PlayerTransport): "LOSSLESS"
// or "HI-RES LOSSLESS" in the small-capitals pill the app uses for counts,
// with the format behind it ("24-bit · 96 kHz · FLAC") on hover. It fades in
// once the player reports the format and keeps its last words while it fades
// out, so the text never changes under the fade.
Rectangle {
    id: badge

    // What to show; empty hides the badge.
    property string text: ""
    property string detail: ""
    readonly property bool shown: badge.text !== ""

    property string shownText: ""
    property string shownDetail: ""

    onTextChanged: {
        if (badge.text !== "") {
            badge.shownText = badge.text
            badge.shownDetail = badge.detail
        }
    }
    onDetailChanged: {
        if (badge.text !== "")
            badge.shownDetail = badge.detail
    }

    implicitWidth: label.implicitWidth + 2 * 7
    implicitHeight: label.implicitHeight + 2 * 2
    radius: height / 2
    color: Theme.neutral
    border.width: 1
    border.color: Theme.stroke
    opacity: badge.shown ? 1 : 0
    visible: opacity > 0

    Accessible.role: Accessible.StaticText
    Accessible.name: badge.shownDetail !== "" ? badge.shownText + ", " + badge.shownDetail : badge.shownText

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.chipFade }
    }

    AppText {
        id: label

        anchors.centerIn: parent
        text: badge.shownText
        font: Theme.pill
        color: Theme.fgSecondary
    }

    HoverHandler {
        id: hover
    }

    ToolTip.visible: hover.hovered && badge.shown && badge.shownDetail !== ""
    ToolTip.text: badge.shownDetail
    ToolTip.delay: 500
}
