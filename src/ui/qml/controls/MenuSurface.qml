import QtQuick
import LastMusicPlayer

// What a menu lies on: frosted glass, tinted enough to read on over any picture.
Item {
    id: surface

    readonly property real cornerRadius: 10

    BoxShadow {
        anchors.fill: parent
        layers: Theme.shadowMenu
        radius: surface.cornerRadius
    }

    // Where the window lets the desktop through there is nothing to blur; this keeps
    // what is behind the menu from showing sharp there.
    Rectangle {
        anchors.fill: parent
        radius: surface.cornerRadius
        color: Theme.surface
    }

    BackdropBlur {
        source: App.fullscreen?.open ? App.effects.fullscreenBackdrop : App.effects.windowBackdrop
        blurPx: 48
        saturate: 1.5
        cornerRadius: surface.cornerRadius
    }

    Rectangle {
        anchors.fill: parent
        radius: surface.cornerRadius
        color: Theme.mixSrgb(Theme.surface, "transparent", 0.78)
        border.width: 1
        border.color: Theme.mixSrgb(Theme.fg, "transparent", 0.12)
    }
}
