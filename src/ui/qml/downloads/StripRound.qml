import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// .offline-cancel: a 28px circle with a faint border (the text colour at
// 12%), the hover colour on hover.
T.Button {
    id: round

    property string iconName: ""
    property int iconSize: 14
    property string toolTipText: ""

    implicitWidth: 28
    implicitHeight: 28
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: toolTipText

    ToolTip.visible: hovered && toolTipText !== ""
    ToolTip.text: toolTipText
    ToolTip.delay: 500

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: round.iconName
            size: round.iconSize
            color: Theme.fg
        }
    }

    background: ButtonSurface {
        radius: height / 2
        border.width: 1
        border.color: Qt.alpha(Theme.fg, 0.12)
        color: round.hovered ? Theme.hover : "transparent"
        focusShown: round.visualFocus
    }
}
