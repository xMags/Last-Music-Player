import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The Settings dropdown's box, behind a picker that opens a list of its own.
Rectangle {
    id: box

    required property T.Button picker

    implicitHeight: SettingsStyle.controlHeight
    radius: SettingsStyle.controlRadius
    color: box.picker.hovered ? SettingsStyle.controlHover : SettingsStyle.control

    ColorFade on color {}
    border.width: 1
    border.color: SettingsStyle.controlBorder

    FocusRing {
        shown: box.picker.visualFocus
        controlRadius: SettingsStyle.controlRadius
    }
}
