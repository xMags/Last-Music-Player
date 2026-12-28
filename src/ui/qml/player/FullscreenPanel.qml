import QtQuick
import LastMusicPlayer

// The glass of the full-screen player's side panels (.fs-panel, styles.css 2265-2275:
// backdrop-filter: blur(24px)).
Rectangle {
    radius: Theme.fullscreenPanelRadius
    color: Theme.fullscreenPanelFill
    border.width: 1
    border.color: Theme.fullscreenPanelBorder

    BackdropBlur {
        z: -1
        source: App.effects.fullscreenBackdrop
        blurPx: 24
        cornerRadius: Theme.fullscreenPanelRadius
    }
}
