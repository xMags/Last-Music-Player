import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// What every dialog shares: the rounded card in the middle of the window, the
// dimmed app behind it, and how it comes and goes. Escape and a press outside
// close it. The content sets `transform: Translate { y: dialog.rise }` to
// come in with the card.
T.Popup {
    id: frame

    property real rise: 0

    readonly property int cornerRadius: 22

    parent: T.Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, (parent ? parent.width : 440) - 48)
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    topPadding: 26
    leftPadding: 28
    rightPadding: 28
    bottomPadding: 24
    modal: true
    focus: true
    closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutside

    T.Overlay.modal: Rectangle {
        color: Theme.scrim

        BackdropBlur {
            z: -1
            source: App.fullscreen?.open ? App.effects.fullscreenPlayer : App.effects.windowBackdrop
            blurPx: 3
        }

        Behavior on opacity {
            enabled: !Motion.reduced
            NumberAnimation { duration: Motion.modal; easing: Motion.easeOut }
        }
    }

    exit: PopupExit {}
    enter: Transition {
        enabled: !Motion.reduced
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Motion.modal; easing: Motion.standard }
        NumberAnimation { target: frame; property: "rise"; from: 6; to: 0; duration: Motion.modal; easing: Motion.standard }
    }

    background: Item {
        transform: Translate { y: frame.rise }

        BoxShadow {
            anchors.fill: parent
            layers: Theme.shadowDialog
            radius: frame.cornerRadius
        }

        Rectangle {
            anchors.fill: parent
            radius: frame.cornerRadius
            color: Theme.surface
            border.width: 1
            border.color: Theme.stroke
        }
    }
}
