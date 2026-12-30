import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The title of an episode in a list, with its download mark: in the accent colour
// while the player holds the episode, and quieter once it was heard.
RowLayout {
    id: title

    required property string text
    required property string remoteUrl
    property bool current: false
    property bool played: false
    // Shows a long title in full, on more lines.
    property bool whole: false
    property color ink: Theme.fg
    property color quietInk: Theme.fgSecondary

    spacing: 6

    AppText {
        id: words

        Layout.fillWidth: true
        // Rounded up: a width snapped down would elide a title that fits.
        Layout.maximumWidth: Math.ceil(implicitWidth)
        text: title.text
        font: Theme.episodeTitle
        lineHeight: Theme.lineHeightEpisodeTitle
        lineHeightMode: Text.FixedHeight
        color: title.ink
        wrapMode: title.whole ? Text.Wrap : Text.NoWrap
        elide: title.whole ? Text.ElideNone : Text.ElideRight
    }

    DownloadMark {
        remoteUrl: title.remoteUrl
    }

    Item { Layout.fillWidth: true }

    states: [
        State {
            name: "current"
            when: title.current
            PropertyChanges { words.color: Theme.accentColor }
        },
        State {
            name: "played"
            when: title.played
            PropertyChanges { words.color: title.quietInk }
        }
    ]
}
