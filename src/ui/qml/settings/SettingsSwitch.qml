import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The switch of Settings, round. Off, a 1px grey border round the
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

    implicitWidth: 40
    implicitHeight: 20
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
        implicitWidth: 40
        implicitHeight: 20
        radius: 10
        color: control.checked ? control.onColor : control.offColor
        border.width: 1
        border.color: control.checked ? control.onColor : control.offBorderColor

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
        }

        Rectangle {
            x: control.checked !== Direction.mirrored ? 24 : 4
            y: 4
            width: 12
            height: 12
            radius: 6
            color: control.checked ? control.onKnobColor : control.offKnobColor

            Behavior on x {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
            }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: 10
            border.color: control.focusColor
        }
    }
}
