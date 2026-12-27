import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The dial's button: the tuned stop's name on a white pill, which plays or pauses its
// stations.
T.AbstractButton {
    id: control

    required property color ink
    property bool playing: false

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 40
    leftPadding: Direction.mirrored ? 20 : 17
    rightPadding: Direction.mirrored ? 17 : 20
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    scale: control.enabled && control.down ? 0.97 : 1
    Accessible.name: control.playing ? qsTr("Pause %1").arg(control.text) : qsTr("Play %1").arg(control.text)

    Behavior on scale {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.playPress; easing: Motion.ease }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Row {
        spacing: 10

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: control.playing ? "pause" : "play"
            size: 16
            color: control.ink
        }

        AppText {
            anchors.verticalCenter: parent.verticalCenter
            text: control.text
            font: Theme.radioStop
            color: control.ink
        }
    }

    background: Item {
        AppRectangularShadow {
            anchors.fill: parent
            visible: !Theme.highContrast
            offset.y: 6
            blur: 18
            color: Qt.rgba(0, 0, 0, control.hovered ? 0.3 : 0.22)
            radius: height / 2
        }

        ButtonSurface {
            anchors.fill: parent
            radius: height / 2
            color: Theme.highContrast ? Theme.accentColor : "white"
            border.width: 0
            rippleEnabled: control.enabled
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: height / 2
            border.color: Theme.highContrast ? Theme.fg : "white"
        }
    }
}
