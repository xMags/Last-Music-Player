import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// A button with words in the full-screen player's top bar, in the look of the
// Lyrics / Up Next switch that stands there for songs.
T.Button {
    id: control

    implicitWidth: caption.implicitWidth + 2 * 18
    implicitHeight: 40
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    contentItem: AppText {
        id: caption

        text: control.text
        font: Theme.fullscreenTabActive
        color: Theme.fullscreenText
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    background: Rectangle {
        id: strip

        radius: 10
        color: control.hovered ? Theme.fullscreenTabActiveFill : Theme.fullscreenTabsFill
        border.width: 1
        border.color: Theme.fullscreenTabsBorder

        Behavior on color {
            enabled: !Motion.reduced
            ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
        }

        BackdropBlur {
            z: -1
            source: App.effects.fullscreenBackdrop
            blurPx: 12
            cornerRadius: strip.radius
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: strip.radius
        }
    }
}
