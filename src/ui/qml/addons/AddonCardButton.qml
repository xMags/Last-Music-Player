import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The one thing to do on an addon's card: a light pill on the card's own colour.
T.Button {
    id: button

    required property color ink
    required property color fill

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 32
    leftPadding: 16
    rightPadding: 16
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: height / 2
        color: Qt.alpha(button.ink, button.hovered || button.down ? 0.88 : 1)

        FocusRing {
            shown: button.visualFocus
            controlRadius: button.height / 2
            border.color: button.ink
        }
    }

    contentItem: AppText {
        text: button.text
        font: Theme.chipLabel
        color: button.fill
        verticalAlignment: Text.AlignVCenter
    }
}
