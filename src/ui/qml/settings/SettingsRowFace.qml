import QtQuick
import LastMusicPlayer

// What a row of Settings is drawn on: a card of its own, or inside a SettingsFold only a line
// above it. `lit` and `pressed` belong to rows that are pressed as a whole.
Item {
    id: face

    required property Item row
    property bool lit: false
    property bool pressed: false
    property bool focusShown: false

    property SettingsFoldBody fold: null
    readonly property bool isLastInFold: fold !== null && row.y + row.height >= fold.height - 1
    readonly property real bottomRadius: fold === null || isLastInFold ? SettingsStyle.cardRadius : 0

    anchors.fill: parent

    Component.onCompleted: {
        for (let up = face.row.parent; up; up = up.parent) {
            if (up instanceof SettingsFoldBody) {
                face.fold = up as SettingsFoldBody
                return
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        // Inside the fold's own border.
        anchors.leftMargin: face.fold !== null ? 1 : 0
        anchors.rightMargin: anchors.leftMargin
        anchors.bottomMargin: face.isLastInFold ? 1 : 0
        topLeftRadius: face.fold === null ? SettingsStyle.cardRadius : 0
        topRightRadius: topLeftRadius
        bottomLeftRadius: face.bottomRadius
        bottomRightRadius: face.bottomRadius
        color: face.pressed ? SettingsStyle.cardPressed : face.lit ? SettingsStyle.cardHover : SettingsStyle.card
        border.width: face.fold === null ? 1 : 0
        border.color: SettingsStyle.cardBorder

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.settingsFade; easing: Motion.ease }
        }
    }

    Rectangle {
        visible: face.fold !== null
        width: parent.width
        height: 1
        color: SettingsStyle.cardBorder
    }

    FocusRing {
        shown: face.focusShown
        controlRadius: SettingsStyle.cardRadius
        offset: -Theme.focusRingWidth
    }
}
