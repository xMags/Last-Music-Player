import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

T.Button {
    id: control

    property bool fullScreen: false
    property bool compact: false
    readonly property SleepTimerViewModel timer: App.playerBar.sleepTimer
    readonly property int diameter: fullScreen ? 46 : 32
    readonly property color ink: timer.active ? (fullScreen ? Theme.fullscreenText : Theme.accentColor)
        : fullScreen ? Theme.fullscreenButtonGlyph : hovered ? Theme.fg : Theme.fgSecondary
    readonly property bool live: App.playerBar.live
    readonly property bool episode: App.playerBar.episode

    implicitWidth: countdown.visible ? contents.implicitWidth + (fullScreen ? 28 : 12) : diameter
    implicitHeight: diameter
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.name: timer.description
    ToolTip.visible: hovered && !menu.visible
    ToolTip.text: timer.description
    ToolTip.delay: 500

    onClicked: {
        if (menu.visible) {
            menu.close()
            return
        }
        timer.prepareMenu()
        if (fullScreen)
            menu.openAt(0, height + 8)
        else
            menu.openAbove(control)
        menu.startAt((width + (Direction.mirrored ? menu.width : -menu.width)) / 2)
    }

    // A station has no end. Do not leave a choice for the previous track on screen.
    onLiveChanged: menu.close()
    onEpisodeChanged: menu.close()
    onVisibleChanged: {
        if (!visible)
            menu.close()
    }

    Connections {
        target: control.timer
        function onChoiceChanged() {
            menu.close()
        }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: Item {
        Row {
            id: contents

            anchors.centerIn: parent
            spacing: 6

            Icon {
                anchors.verticalCenter: parent.verticalCenter
                name: control.fullScreen ? "fullscreen-sleep" : "snooze"
                size: 20
                color: control.ink
            }

            AppText {
                id: countdown

                anchors.verticalCenter: parent.verticalCenter
                visible: !control.compact && text !== ""
                text: control.timer.remaining
                font: control.fullScreen ? Theme.speedLabel : Theme.qualityLabel
                color: control.ink
            }
        }
    }

    background: Rectangle {
        radius: height / 2
        color: control.hovered ? (control.fullScreen ? Theme.fullscreenButtonHover : Theme.hover) : "transparent"

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.controlFade; easing: Motion.ease }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: height / 2
        }
    }

    ActionMenu {
        id: menu

        heading: qsTr("Sleep timer")
        trailingCheck: true
        items: control.timer.menu
        onTriggered: itemId => control.timer.choose(itemId)
    }
}
