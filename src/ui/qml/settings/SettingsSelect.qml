import QtQuick
import LastMusicPlayer

// The dropdown of Settings: the app's dropdown in the Settings box. A long choice,
// such as a device's name, ends in "...". The open list is the app's.
AppSelect {
    id: select

    implicitWidth: Math.min(280, Math.max(200, implicitContentWidth + leftPadding + rightPadding))
    implicitHeight: SettingsStyle.controlHeight
    font: Qt.font({ family: SettingsStyle.family, pixelSize: 13 })

    background: Rectangle {
        implicitWidth: 200
        implicitHeight: SettingsStyle.controlHeight
        radius: SettingsStyle.controlRadius
        color: select.enabled && select.hovered ? SettingsStyle.controlHover : SettingsStyle.control
        border.width: 1
        border.color: SettingsStyle.controlBorder

        FocusRing {
            shown: select.visualFocus
            controlRadius: SettingsStyle.controlRadius
        }
    }
}
