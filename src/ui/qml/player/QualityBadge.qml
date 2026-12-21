import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// The playing song's quality in the player bar (see PlayerBar): a wave mark
// and "Lossless" or "Hi-Res Lossless" on one line. A click shows the format
// ("24-bit · 96 kHz · FLAC") for a few seconds. It fades in once the player
// reports the format and keeps its last words while it fades out, so the
// text never changes under the fade.
Row {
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
        } else {
            detailTip.close()
        }
    }
    onDetailChanged: {
        if (badge.text !== "")
            badge.shownDetail = badge.detail
    }

    spacing: 6
    opacity: badge.shown ? 1 : 0
    visible: opacity > 0

    Accessible.role: Accessible.Button
    Accessible.name: badge.shownText
    Accessible.description: badge.shownDetail
    Accessible.onPressAction: detailTip.toggle()

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.chipFade }
    }

    Icon {
        anchors.verticalCenter: parent.verticalCenter
        name: "wave"
        size: 16
        color: Theme.fgSecondary
    }

    AppText {
        anchors.verticalCenter: parent.verticalCenter
        text: badge.shownText
        font: Theme.qualityLabel
        lineHeight: Theme.lineHeightQualityLabel
        lineHeightMode: Text.FixedHeight
        color: Theme.fgSecondary
    }

    HoverHandler {
        cursorShape: badge.shownDetail !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    TapHandler {
        enabled: badge.shown && badge.shownDetail !== ""
        onTapped: detailTip.toggle()
    }

    ToolTip {
        id: detailTip

        function toggle() {
            if (detailTip.visible)
                detailTip.close()
            else if (badge.shownDetail !== "")
                detailTip.open()
        }

        text: badge.shownDetail
        timeout: 4000
    }
}
