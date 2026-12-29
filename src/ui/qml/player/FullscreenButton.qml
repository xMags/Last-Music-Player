import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// A round button of the full-screen player (.fs-btn, styles.css 2179-2192):
// 46px (52px for the skip buttons), a light glyph that is white for skips
// or `active`, which also stands on a faint white disc, as under the pointer.
// `badge` draws the small repeat-one mark (styles.css 2333-2339).
T.Button {
    id: control

    required property string iconName
    property real iconSize: 20
    property bool skip: false
    property bool active: false
    property string badge: ""
    // Shown under the pointer, for a button whose picture needs a word.
    property string hint: ""

    implicitWidth: skip ? 52 : 46
    implicitHeight: implicitWidth
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.45
    ToolTip.visible: hovered && hint !== ""
    ToolTip.text: hint
    ToolTip.delay: 500

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: control.iconName
            size: control.iconSize
            color: control.active || control.skip ? Theme.fullscreenText : Theme.fullscreenButtonGlyph

            Behavior on color {
                enabled: !Motion.reduced
                ColorAnimation { duration: Motion.controlFade; easing: Motion.ease }
            }
        }

        AppText {
            anchors.top: parent.top
            anchors.right: parent.right
            anchors.topMargin: 7
            anchors.rightMargin: 7
            visible: control.badge !== ""
            text: control.badge
            font: Theme.fullscreenRepeatBadge
            color: Theme.fullscreenText
        }
    }

    background: Rectangle {
        radius: width / 2
        color: control.active ? Theme.fullscreenTabActiveFill : control.hovered ? Theme.fullscreenButtonHover : "transparent"

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: width / 2
        }
    }
}
