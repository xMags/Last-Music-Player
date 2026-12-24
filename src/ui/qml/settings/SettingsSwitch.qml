import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The switch of Settings: 44 by 24, round. Off, a 1px grey border round the
// page colour with a grey knob at the left; on, the accent with a dark knob
// at the right. A card in colours of its own sets others.
T.AbstractButton {
    id: control

    property color onColor: Theme.accentColor
    property color onKnobColor: Theme.accentInk
    property color offColor: SettingsStyle.field
    property color offBorderColor: SettingsStyle.off
    property color offKnobColor: Theme.fgSecondary
    property color focusColor: Theme.accentColor

    implicitWidth: 44
    implicitHeight: 24
    checkable: true
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    // The button writes its own `checkable` here; it is one all the same.
    Accessible.onCheckableChanged: Accessible.checkable = true
    Accessible.checked: checked

    HoverHandler {
        cursorShape: control.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    background: Rectangle {
        implicitWidth: 44
        implicitHeight: 24
        radius: 12
        color: control.checked ? control.onColor : control.offColor
        border.width: 1
        border.color: control.checked ? control.onColor : control.offBorderColor

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
        }

        // 4px inside the border.
        Rectangle {
            x: control.checked !== Direction.mirrored ? 25 : 5
            y: 5
            width: 14
            height: 14
            radius: 7
            color: control.checked ? control.onKnobColor : control.offKnobColor

            Behavior on x {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
            }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: 12
            border.color: control.focusColor
        }
    }
}
