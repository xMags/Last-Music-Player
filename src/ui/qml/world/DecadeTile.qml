import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A decade: its number, large, in the accent.
T.AbstractButton {
    id: tile

    required property string title

    implicitHeight: 104
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: tile.title

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: 16
        color: tile.hovered ? Theme.accentSoft2 : Theme.accentSoft

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.menuItemFade; easing: Motion.linear }
        }

        FocusRing {
            shown: tile.visualFocus
        }
    }

    contentItem: AppText {
        text: tile.title
        font: Theme.viewTitle
        color: Theme.accentColor
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
