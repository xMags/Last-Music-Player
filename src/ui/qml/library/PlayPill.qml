import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A collection header's Play (.collection-play, views.css 487-504): a 40px
// accent pill with the play glyph and "Play", lifted 1px on hover. A podcast's says
// whether it plays, or goes on in the middle of an episode.
T.AbstractButton {
    id: control

    property bool playing: false
    property bool started: false
    readonly property string startText: started ? qsTr("Continue") : qsTr("Play")

    implicitWidth: row.implicitWidth + 18 + 22
    implicitHeight: 40
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    text: playing ? qsTr("Pause") : startText
    transform: Translate { y: control.hovered && !control.down ? -1 : 0 }

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    contentItem: Item {
        Row {
            id: row

            x: Direction.place(18, width, control.width) - control.leftPadding
            anchors.verticalCenter: parent.verticalCenter
            spacing: 8

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: control.playing ? "pause" : "play"
                size: 14
                color: "white"
            }

            AppText {
                text: control.text
                font: Theme.collectionPlay
                color: "white"
            }
        }
    }

    background: Item {
        BoxShadow {
            anchors.fill: parent
            layers: control.hovered ? Theme.shadowButtonHover : Theme.shadowButton
            radius: 20
        }

        ButtonSurface {
            anchors.fill: parent
            radius: 20
            color: Theme.accentFill
            focusShown: control.visualFocus
        }
    }
}
