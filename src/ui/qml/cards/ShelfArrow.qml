import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import LastMusicPlayer

// A shelf's arrow: a slim button in the page's side gutter, beside the covers and
// never over a whole one. It fades in while the shelf is hovered and takes no clicks
// while hidden.
T.AbstractButton {
    id: arrow

    // What it does, for its tooltip and for screen readers.
    required property string hint
    property bool pointsBack: false
    property bool shown: false

    implicitWidth: 23
    implicitHeight: 41
    opacity: shown || visualFocus ? 1 : 0
    enabled: opacity > 0
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    Accessible.name: hint
    ToolTip.visible: hovered && shown
    ToolTip.text: hint
    ToolTip.delay: 500

    Behavior on opacity {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.chipFade }
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    // The page's own colour, seen only where a half-scrolled card passes under it.
    background: Rectangle {
        radius: Theme.radiusSm
        color: Qt.alpha(Theme.page, 0.85)

        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: arrow.hovered || arrow.visualFocus ? Theme.hover : "transparent"

            ColorFade on color {}
        }
    }

    contentItem: Item {
        Icon {
            anchors.centerIn: parent
            name: "chevron"
            size: 37
            color: arrow.hovered ? Theme.fg : Theme.fgSecondary
            rotation: arrow.pointsBack ? 180 : 0
            scale: arrow.down && !Motion.reduced ? 0.86 : 1

            ColorFade on color {}
            Behavior on scale {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.playPress; easing: Motion.standard }
            }
        }
    }
}
