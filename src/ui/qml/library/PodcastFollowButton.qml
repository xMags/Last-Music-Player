import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A podcast's Follow: an outlined pill in the accent colour, with a check once it is
// followed.
T.Button {
    id: control

    property bool followed: false

    implicitHeight: 40
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    leftPadding: Direction.mirrored ? 18 : 14
    rightPadding: Direction.mirrored ? 14 : 18
    spacing: 8
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    font: Theme.quickTitle
    text: followed ? qsTr("Following") : qsTr("Follow")
    Accessible.checkable: true
    Accessible.checked: followed

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Row {
        spacing: control.spacing

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: control.followed ? "check" : "plus"
            size: 18
            color: Theme.accentColor
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            font: control.font
            color: Theme.accentColor
        }
    }

    background: ButtonSurface {
        radius: height / 2
        border.width: 1
        border.color: Qt.alpha(Theme.fg, 0.18)
        color: control.hovered ? Theme.surface : Qt.alpha(Theme.surface, 0.8)
        fadeEasing: Motion.linear
        focusShown: control.visualFocus
    }
}
