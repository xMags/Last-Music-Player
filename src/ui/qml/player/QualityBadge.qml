import QtQuick
import LastMusicPlayer

// The playing song's quality in the player bar (see PlayerBar): a wave mark,
// "Lossless" or "Hi-Res Lossless" under it, and the format below that
// ("24-bit · 96 kHz · FLAC"). It fades in once the player reports the
// format and keeps its last words while it fades out, so the text never
// changes under the fade.
Column {
    id: badge

    // What to show; empty hides the mark.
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

    spacing: 1
    opacity: badge.shown ? 1 : 0
    visible: opacity > 0

    Accessible.role: Accessible.StaticText
    Accessible.name: badge.shownDetail !== "" ? badge.shownText + ", " + badge.shownDetail : badge.shownText

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.chipFade }
    }

    Icon {
        anchors.horizontalCenter: parent.horizontalCenter
        name: "wave"
        size: 18
        color: Theme.fgSecondary
    }

    AppText {
        anchors.horizontalCenter: parent.horizontalCenter
        text: badge.shownText
        font: Theme.qualityLabel
        lineHeight: Theme.lineHeightQualityLabel
        lineHeightMode: Text.FixedHeight
        color: Theme.fgSecondary
    }

    AppText {
        anchors.horizontalCenter: parent.horizontalCenter
        visible: badge.shownDetail !== ""
        text: badge.shownDetail
        font: Theme.qualityDetail
        lineHeight: Theme.lineHeightQualityDetail
        lineHeightMode: Text.FixedHeight
        color: Theme.fgTertiary
    }
}
