import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// Follow on the Library's Artists page: a quiet pill that reads Following once it is.
T.AbstractButton {
    id: control

    property bool followed: false

    implicitWidth: label.implicitWidth + 2 * 16
    implicitHeight: 36
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity
    text: followed ? qsTr("Following") : qsTr("Follow")
    Accessible.name: followed ? qsTr("Unfollow this artist") : qsTr("Follow this artist")

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    contentItem: Item {
        AppText {
            id: label

            anchors.centerIn: parent
            text: control.text
            font: Theme.buttonLabel
            color: control.followed ? Theme.accentColor : Theme.fg
        }
    }

    background: ButtonSurface {
        radius: height / 2
        color: control.hovered ? Theme.controlHover : Theme.neutral
        border.width: 1
        border.color: Theme.stroke
        focusShown: control.visualFocus
    }
}
