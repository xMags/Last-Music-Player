import QtQuick
import LastMusicPlayer

// The playing song's quality in the player bar and the full-screen player: the
// lossless mark and "Lossless" or "Hi-Res Lossless" on one line. A click opens a
// dialog with the format and the way to its settings. It fades in once the
// player reports the format and keeps its last words while it fades out, so
// the text never changes under the fade.
Item {
    id: badge

    // What to show; empty hides the badge.
    property string text: ""
    property string detail: ""
    // What the quality means for the listener, in the dialog.
    property string meaning: ""
    // In the full-screen player, which is dark in every theme.
    property bool onDark: false
    readonly property bool shown: badge.text !== ""

    property string shownText: ""
    property string shownDetail: ""
    property string shownMeaning: ""

    readonly property bool lit: hover.hovered || dialog.visible
    readonly property color ink: {
        if (badge.onDark)
            return badge.lit ? Theme.fullscreenText : Theme.fullscreenTimeText
        return badge.lit ? Theme.fg : Theme.fgSecondary
    }

    signal settingsRequested()

    function toggleDialog() {
        if (dialog.showing)
            dialog.close()
        else if (badge.shown && badge.shownDetail !== "")
            dialog.open()
    }

    onTextChanged: {
        if (badge.text === "") {
            dialog.close()
            return
        }
        badge.shownText = badge.text
        badge.shownDetail = badge.detail
        badge.shownMeaning = badge.meaning
    }
    onDetailChanged: {
        if (badge.text !== "")
            badge.shownDetail = badge.detail
    }
    onMeaningChanged: {
        if (badge.text !== "")
            badge.shownMeaning = badge.meaning
    }

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight
    opacity: badge.shown ? 1 : 0
    visible: opacity > 0

    activeFocusOnTab: badge.shown
    Keys.onReturnPressed: badge.toggleDialog()
    Keys.onEnterPressed: badge.toggleDialog()
    Keys.onSpacePressed: badge.toggleDialog()

    Accessible.role: Accessible.Button
    Accessible.name: badge.shownText
    Accessible.description: badge.shownDetail
    Accessible.onPressAction: badge.toggleDialog()

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.chipFade }
    }

    FocusRing {
        shown: badge.activeFocus
        controlRadius: 4
    }

    Row {
        id: label

        spacing: 6

        // The mark is shorter than its square icon: the row keeps the mark's
        // height.
        Item {
            width: 24
            height: 16

            Icon {
                anchors.centerIn: parent
                name: "lossless"
                size: 24
                color: badge.ink
            }
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: badge.shownText
            font: Theme.qualityLabel
            lineHeight: Theme.lineHeightQualityLabel
            lineHeightMode: Text.FixedHeight
            color: badge.ink
        }
    }

    HoverHandler {
        id: hover

        cursorShape: badge.shownDetail !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    TapHandler {
        enabled: badge.shown && badge.shownDetail !== ""
        onTapped: badge.toggleDialog()
    }

    QualityDialog {
        id: dialog

        quality: badge.shownText
        format: badge.shownDetail
        meaning: badge.shownMeaning
        onSettingsRequested: badge.settingsRequested()
    }
}
