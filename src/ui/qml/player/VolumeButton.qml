import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// The speaker of the player bar. Its waves show how loud it is; a click opens the
// volume above it, and the mouse wheel changes it without opening anything.
PlayerBarButton {
    id: control

    readonly property real level: App.playerBar.volumeRatio
    readonly property real wheelStep: 0.05
    // Turns of the wheel too small for a whole percent yet; a touchpad sends many.
    property real pendingTurn: 0

    function iconFor(ratio: real): string {
        if (ratio <= 0)
            return "player-volume-mute"
        if (ratio <= 1 / 3)
            return "player-volume-low"
        return ratio <= 2 / 3 ? "player-volume-half" : "player-volume"
    }

    // Turning the wheel up brings a muted player back at the volume it had.
    function turnBy(steps: real) {
        pendingTurn += steps * wheelStep * 100
        const percent = Math.trunc(pendingTurn)
        if (percent === 0)
            return

        pendingTurn -= percent
        if (!App.playerBar.muted)
            App.playerBar.setVolumeRatio(control.level + percent / 100)
        else if (percent > 0)
            App.playerBar.toggleMute()
    }

    label: qsTr("Volume")
    iconName: iconFor(level)
    opened: popup.visible
    ToolTip.visible: hovered && !popup.visible
    onClicked: popup.showing ? popup.close() : popup.open()
    onVisibleChanged: {
        if (!visible)
            popup.close()
    }

    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => control.turnBy(event.angleDelta.y / 120)
    }

    T.Popup {
        id: popup

        // Open and not on its way out: `visible` lasts until it has faded away.
        property bool showing: false

        onAboutToShow: showing = true
        onAboutToHide: showing = false

        // Over the button, kept inside the window by the margins.
        x: (control.width - width) / 2
        y: -height - 14
        width: 256
        height: 56
        margins: 12
        focus: true
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        onOpened: slider.forceActiveFocus(Qt.PopupFocusReason)

        enter: Transition {
            enabled: !Motion.reduced
            NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.menuDuration; easing: Motion.menu }
        }
        exit: Transition {
            enabled: !Motion.reduced
            NumberAnimation { property: "opacity"; to: 0; duration: Motion.menuDuration; easing: Motion.menu }
        }

        background: Rectangle {
            radius: Theme.radiusLg
            color: Theme.surface
            border.color: Theme.stroke

            BoxShadow {
                anchors.fill: parent
                z: -1
                radius: Theme.radiusLg
                layers: Theme.shadowFlyout
            }
        }

        contentItem: Item {
            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => control.turnBy(event.angleDelta.y / 120)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 8

                PlayerBarButton {
                    label: App.playerBar.muted ? qsTr("Unmute") : qsTr("Mute")
                    iconName: control.level > 0 ? "player-volume-low" : "player-volume-mute"
                    onClicked: App.playerBar.toggleMute()
                }

                AppSlider {
                    id: slider

                    Layout.fillWidth: true
                    Accessible.name: qsTr("Volume")
                    valueText: App.playerBar.volumeLabelAt(slider.value)
                    sourceValue: control.level
                    bubbleText: App.playerBar.volumeLabelAt(slider.hoverRatio)
                    onMoved: App.playerBar.setVolumeRatio(slider.value)
                }

                PlayerBarButton {
                    label: qsTr("Full volume")
                    iconName: "player-volume"
                    onClicked: App.playerBar.setVolumeRatio(1)
                }
            }
        }
    }
}
