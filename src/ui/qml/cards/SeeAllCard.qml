import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The card at the end of a row that leads to all of it.
T.AbstractButton {
    id: card

    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: text

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    HoverRise {
        id: rise

        lifted: card.hovered
    }

    background: ButtonSurface {
        transform: rise
        radius: Theme.radius2xl
        color: card.hovered ? Theme.surface : Theme.hover
        fadeDuration: Motion.controlFade
        focusShown: card.visualFocus
    }

    contentItem: Item {
        transform: rise
        Column {
            anchors.centerIn: parent
            width: parent.width - 24
            spacing: 10

            Icon {
                anchors.horizontalCenter: parent.horizontalCenter
                name: "chevron"
                size: 30
                color: Theme.fg
                rotation: Direction.mirrored ? 180 : 0
            }

            AppText {
                width: parent.width
                text: card.text
                font: Theme.quickTitle
                color: Theme.fg
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
            }
        }
    }
}
