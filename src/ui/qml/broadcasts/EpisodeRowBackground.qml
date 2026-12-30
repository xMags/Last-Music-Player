import QtQuick
import LastMusicPlayer

// What lies behind an episode in a list: tinted while the player holds the episode,
// lit under the pointer.
Rectangle {
    id: background

    required property EpisodeButton episode
    property real focusRadius: radius
    property color hoverColor: Theme.rowHover

    color: "transparent"

    FocusRing {
        shown: background.episode.visualFocus
        controlRadius: background.focusRadius
        offset: -2
    }

    states: [
        State {
            name: "current"
            when: background.episode.current
            PropertyChanges { background.color: Theme.accentSel }
        },
        State {
            name: "hovered"
            when: background.episode.hovered
            PropertyChanges { background.color: background.hoverColor }
        }
    ]
}
