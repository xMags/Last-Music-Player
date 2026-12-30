import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// One choice of a list where several can be ticked. A choice that is `refused` cannot be
// ticked and, unless it is ticked already, fades. The owner binds `checked` back.
T.AbstractButton {
    id: tick

    // A quieter word after the text.
    property string detail: ""
    property bool refused: false

    readonly property bool faded: refused && !checked

    implicitHeight: Math.max(36, label.implicitHeight + 2 * 6)
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.CheckBox
    Accessible.checkable: true
    // The button writes its own `checkable` here; it is one all the same.
    Accessible.onCheckableChanged: Accessible.checkable = true
    Accessible.checked: checked
    Accessible.name: tick.text

    HoverHandler {
        cursorShape: tick.refused ? Qt.ForbiddenCursor : Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: SettingsStyle.controlRadius
        color: tick.hovered && !tick.refused ? Theme.hover : "transparent"
    }

    contentItem: Item {
        Rectangle {
            id: box

            anchors.left: parent.left
            anchors.leftMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: 18
            height: 18
            radius: 4
            opacity: tick.faded ? 0.45 : 1
            color: tick.checked ? Theme.accentColor : "transparent"
            border.width: 1
            border.color: tick.checked ? Theme.accentColor : Theme.mixSrgb(Theme.fg, "transparent", 0.5)

            Behavior on color {
                enabled: !Motion.reduced
                ColorAnimation { duration: Motion.settingsFade; easing: Motion.ease }
            }

            Icon {
                anchors.centerIn: parent
                visible: tick.checked
                name: "check"
                size: 12
                color: Theme.accentInk
            }

            FocusRing {
                shown: tick.visualFocus
                controlRadius: 4
            }
        }

        Flow {
            id: label

            anchors.left: box.right
            anchors.leftMargin: 10
            anchors.right: parent.right
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8
            opacity: tick.faded ? 0.45 : 1

            AppText {
                text: tick.text
                font: Theme.settingsLanguageText
                lineHeight: Theme.lineHeightSettingsLanguageText
                lineHeightMode: Text.FixedHeight
                color: Theme.fg
            }

            AppText {
                visible: tick.detail !== ""
                height: Theme.lineHeightSettingsLanguageText
                verticalAlignment: Text.AlignBottom
                text: tick.detail
                font: Theme.settingsLanguageNative
                color: Theme.fgTertiary
            }
        }
    }
}
