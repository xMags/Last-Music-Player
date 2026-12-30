import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// .offline-retry: 28px, padded 0 12px, an accent border and text, radius
// 9px, 12px 600; an icon 6px before the text for Resume.
T.Button {
    id: pill

    property string iconName: ""

    implicitHeight: 28
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    leftPadding: 12
    rightPadding: 12
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Row {
        spacing: 6

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: pill.iconName !== ""
            name: pill.iconName
            size: 12
            color: Theme.accentColor
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: pill.text
            font: Theme.stripAction
            color: Theme.accentColor
        }
    }

    background: ButtonSurface {
        radius: 9
        border.width: 1
        border.color: Theme.accentColor
        color: pill.hovered ? Theme.hover : "transparent"
        focusShown: pill.visualFocus
    }
}
