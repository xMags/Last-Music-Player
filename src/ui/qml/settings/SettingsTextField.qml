import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A text field of Settings: a 1px border round the page colour, the accent
// while typing in it.
T.TextField {
    id: control

    implicitWidth: 220
    implicitHeight: SettingsStyle.controlHeight
    leftPadding: 12
    rightPadding: 12
    horizontalAlignment: Direction.mirrored ? TextInput.AlignLeft : undefined
    verticalAlignment: TextInput.AlignVCenter
    font.family: SettingsStyle.family
    font.pixelSize: 13
    color: SettingsStyle.title
    placeholderTextColor: SettingsStyle.description
    selectionColor: Theme.accentSoft
    selectedTextColor: SettingsStyle.title
    opacity: enabled ? 1 : Theme.disabledOpacity

    background: Rectangle {
        implicitWidth: 220
        implicitHeight: SettingsStyle.controlHeight
        radius: SettingsStyle.controlRadius
        color: SettingsStyle.field
        border.width: 1
        border.color: control.activeFocus ? Theme.accentColor : SettingsStyle.controlBorder

        AppText {
            anchors.fill: parent
            anchors.leftMargin: control.leftPadding
            anchors.rightMargin: control.rightPadding
            visible: control.length === 0
            text: control.placeholderText
            font: control.font
            color: control.placeholderTextColor
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
}
