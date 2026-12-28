import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// How fast the podcast episode plays, as a button with the other speeds. Another
// device keeps a speed of its own: there the button hides but keeps its place, so
// that Play stays in the middle.
T.Button {
    id: control

    property color ink: Theme.fgSecondary
    property color litInk: Theme.fg
    property color litGround: Theme.hover

    text: App.podcastSpeed.text
    enabled: !App.playerBar.remote && !App.cast.active
    opacity: enabled ? 1 : 0
    implicitWidth: 32
    implicitHeight: implicitWidth
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: qsTr("Playback speed, %1").arg(text)
    ToolTip.visible: hovered && !menu.visible
    ToolTip.text: qsTr("Playback speed")
    ToolTip.delay: 500
    onClicked: {
        App.podcastSpeed.prepareMenu()
        menu.openAbove(control)
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: AppText {
        text: control.text
        font: Theme.speedLabel
        color: control.hovered ? control.litInk : control.ink
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        radius: width / 2
        color: control.hovered ? control.litGround : "transparent"

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: width / 2
        }
    }

    ActionMenu {
        id: menu

        heading: qsTr("Playback speed")
        items: App.podcastSpeed.menu
        onTriggered: itemId => App.podcastSpeed.choose(itemId)
    }
}
