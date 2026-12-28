pragma Singleton

import QtQuick
import LastMusicPlayer

// The colours of the Addons page that the theme has no name for. The cards are
// dark in both themes; Windows' high contrast replaces their colours with the
// system's.
QtObject {
    // Small print. The theme's tertiary text is too faint on a card in the
    // light theme.
    readonly property color quietText: Theme.mixSrgb(Theme.fgSecondary, Theme.fgTertiary, 0.6)
    readonly property color ready: Theme.highContrast ? Theme.fg : Theme.dark ? "#5FD39B" : "#0F7A4A"
    readonly property color danger: Theme.danger
    readonly property color dash: Theme.highContrast ? Theme.fg : Qt.alpha(Theme.fg, 0.3)

    readonly property color cardInk: Theme.highContrast ? Theme.fg : "#FFFFFF"
    // Switched off or paused.
    readonly property color cardQuiet: Theme.dark ? "#3A3F41" : "#666C6F"
    readonly property color melometa: "#06303A"
    readonly property color melometaLogoStart: "#7C8CFF"
    readonly property color melometaLogoEnd: "#4326C9"
    readonly property color radiometa: "#3D1026"
    readonly property color radiometaLogoStart: "#FFA25C"
    readonly property color radiometaLogoEnd: "#D21F5B"
    readonly property color logoQuietStart: "#A3A9AB"
    readonly property color logoQuietEnd: "#7B8184"

    readonly property int cardRadius: 18
    // What the three objects of an AddonShelf take of the end of a card.
    readonly property int shelfReach: 476

    function logoRadius(size: real): real {
        return size * 0.28
    }
}
