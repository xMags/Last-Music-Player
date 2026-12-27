import QtQuick
import LastMusicPlayer

// The see-through box of a control on a coloured ground (the Live radio page's stage).
Rectangle {
    id: box

    // Hovered, or typed into.
    property bool lit: false
    property bool focused: false

    radius: Theme.radiusLg
    color: Theme.highContrast ? Theme.surface : Qt.rgba(1, 1, 1, box.lit ? 0.24 : 0.16)
    border.width: 1
    border.color: Theme.highContrast ? Theme.stroke : Qt.rgba(1, 1, 1, 0.3)

    Behavior on color {
        enabled: !Motion.reduced
        ColorAnimation { duration: Motion.chipFade; easing: Motion.ease }
    }

    FocusRing {
        shown: box.focused
        controlRadius: box.radius
        offset: 0
        border.color: Theme.highContrast ? Theme.accentColor : "white"
    }
}
