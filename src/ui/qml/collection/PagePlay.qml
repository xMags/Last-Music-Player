import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// Play, on a page with a picture (PictureHeader): a wide quiet pill.
T.AbstractButton {
    id: control

    required property pageLook look

    implicitWidth: Math.max(160, row.implicitWidth + 20 + 24)
    implicitHeight: 44
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    text: qsTr("Play")
    scale: down && !Motion.reduced ? 0.97 : 1

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    Behavior on scale {
        NumberAnimation { duration: Motion.chipFade; easing: Motion.ease }
    }

    contentItem: Item {
        Row {
            id: row

            anchors.centerIn: parent
            spacing: 6

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: "player-play"
                size: 18
                color: control.look.text
            }

            AppText {
                anchors.verticalCenter: parent.verticalCenter
                text: control.text
                font.family: Theme.collectionPlay.family
                font.weight: Font.Bold
                font.pixelSize: 16
                color: control.look.text
            }
        }
    }

    background: ButtonSurface {
        radius: height / 2
        color: control.hovered ? Qt.alpha(control.look.text, 0.18) : control.look.button
        focusShown: control.visualFocus
    }
}
