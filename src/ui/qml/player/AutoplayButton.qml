import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// Turns autoplay on and off beside the headings of Up Next. Greyed out while repeat is
// on, when autoplay adds nothing.
Item {
    id: root

    property bool onDark: false

    readonly property bool isActive: App.queueRail.autoplayOn && !App.queueRail.autoplayPaused
    readonly property color restInk: onDark ? Theme.fullscreenButtonGlyph : Theme.fg
    readonly property color activeInk: onDark ? Theme.fullscreenText : Theme.accentColor
    readonly property color activeGround: onDark ? Theme.fullscreenButtonHover : Theme.accentSel
    readonly property color hoverGround: onDark ? Theme.fullscreenRowHover : Theme.hover

    implicitWidth: 40
    implicitHeight: 34
    visible: App.queueRail.autoplayOffered

    // Outside the button: a greyed one gets no pointer of its own.
    HoverHandler {
        id: hover

        cursorShape: button.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }

    ToolTip.visible: hover.hovered
    ToolTip.text: App.queueRail.autoplayPaused ? qsTr("Paused while repeat is on") : qsTr("Autoplay")
    ToolTip.delay: 500

    T.AbstractButton {
        id: button

        anchors.fill: parent
        enabled: !App.queueRail.autoplayPaused
        opacity: enabled ? 1 : Theme.disabledOpacity
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.CheckBox
        Accessible.name: qsTr("Autoplay")
        Accessible.checkable: true
        Accessible.checked: App.queueRail.autoplayOn
        onClicked: App.queueRail.toggleAutoplay()

        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                name: "infinity-strong"
                size: 22
                color: root.isActive ? root.activeInk : root.restInk
            }
        }

        background: Rectangle {
            radius: height / 2
            color: root.isActive ? root.activeGround
                 : hover.hovered && button.enabled ? root.hoverGround : "transparent"

            Behavior on color {
                enabled: !Motion.reduced
                ColorAnimation { duration: Motion.controlFade; easing: Motion.ease }
            }

            FocusRing {
                shown: button.visualFocus
                controlRadius: height / 2
            }
        }
    }
}
