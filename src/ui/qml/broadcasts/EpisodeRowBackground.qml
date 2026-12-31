import QtQuick
import LastMusicPlayer

// What lies behind an episode in a list: tinted while the player holds the episode,
// lit under the pointer.
Rectangle {
    id: background

    required property EpisodeButton episode
    property real focusRadius: radius
    property color hoverColor: Theme.rowHover

    color: episode.current ? Theme.accentSel : "transparent"

    HoverTint {
        radius: background.radius
        color: background.hoverColor
        shown: background.episode.hovered && !background.episode.current
    }

    FocusRing {
        shown: background.episode.visualFocus
        controlRadius: background.focusRadius
        offset: -2
    }
}
