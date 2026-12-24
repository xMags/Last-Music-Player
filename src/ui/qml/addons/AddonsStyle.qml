pragma Singleton

import QtQuick
import LastMusicPlayer

// The colours of the Addons page that the theme has no name for. The
// Melometa card is dark in both themes; Windows' high contrast replaces its
// colours with the system's.
QtObject {
    // Small print. The theme's tertiary text is too faint on a card in the
    // light theme.
    readonly property color quietText: Theme.mixSrgb(Theme.fgSecondary, Theme.fgTertiary, 0.6)
    readonly property color ready: Theme.highContrast ? Theme.fg : Theme.dark ? "#5FD39B" : "#0F7A4A"
    readonly property color danger: Theme.danger
    readonly property color dash: Theme.highContrast ? Theme.fg : Qt.alpha(Theme.fg, 0.3)

    readonly property color melometa: "#06303A"
    // The same card switched off or paused.
    readonly property color melometaQuiet: Theme.dark ? "#3A3F41" : "#666C6F"
    readonly property color melometaInk: Theme.highContrast ? Theme.fg : "#FFFFFF"
    readonly property color globeStart: "#2FD0E6"
    readonly property color globeEnd: "#0086A8"
    readonly property color globeQuietStart: "#A3A9AB"
    readonly property color globeQuietEnd: "#7B8184"

    readonly property int cardRadius: 18
}
