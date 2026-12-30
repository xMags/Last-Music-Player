import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// Play, on a page with a picture (PictureHeader) and in the bars over scrolled pages: a wide
// quiet pill. A podcast's says whether
// it plays, or goes on in the middle of an episode.
T.AbstractButton {
    id: control

    required property pageLook look
    property bool playing: false
    property bool started: false
    property real minimumWidth: 160
    readonly property string startText: started ? qsTr("Continue") : qsTr("Play")

    implicitWidth: Math.max(minimumWidth, row.implicitWidth + 20 + 24)
    implicitHeight: 44
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    text: playing ? qsTr("Pause") : startText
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
                name: control.playing ? "player-pause" : "player-play"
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
