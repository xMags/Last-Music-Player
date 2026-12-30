import QtQuick
import QtQuick.Controls
import LastMusicPlayer

// A button of the player bar beside the song or at its end: a strong outline icon in
// the full text colour, with its name as the tooltip.
IconButton {
    id: button

    required property string label

    implicitWidth: 36
    iconSize: 22
    ink: Theme.fg
    Accessible.name: label
    ToolTip.visible: hovered
    ToolTip.text: label
    ToolTip.delay: 500
}
