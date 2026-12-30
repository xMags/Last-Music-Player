import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// What stands beside the song in the full-screen player, straight on its silk: the lyrics,
// which fade out towards the top and bottom, or Up Next, whose header stays put while the
// rows scroll below it.
Item {
    id: side

    // The free space below the last row of Up Next.
    property real bottomInset: 0
    property int lyricsTextSize: 26

    // The page chosen last: it stays while the panel fades away.
    property bool onQueue: false

    Binding on onQueue {
        when: App.fullscreen.sidePanelShown
        value: App.fullscreen.queueChosen
        restoreMode: Binding.RestoreNone
    }

    component PageFade: NumberAnimation {
        duration: Motion.artCrossfade
        easing: Motion.ease
    }

    LyricsPanel {
        anchors.fill: parent
        visible: opacity > 0
        enabled: !side.onQueue
        opacity: side.onQueue ? 0 : 1
        fullscreen: true
        fullscreenTextSize: side.lyricsTextSize

        Behavior on opacity {
            enabled: !Motion.reduced
            PageFade {}
        }
    }

    ColumnLayout {
        width: Math.min(parent.width, 600)
        height: parent.height
        visible: opacity > 0
        enabled: side.onQueue
        opacity: side.onQueue ? 1 : 0
        spacing: 0

        Behavior on opacity {
            enabled: !Motion.reduced
            PageFade {}
        }

        QueueSectionHeader {
            Layout.fillWidth: true
            Layout.bottomMargin: 10
            isFullscreen: true
            labelColor: Theme.fullscreenSecondaryText
            statusColor: Theme.fullscreenSecondaryText
            clearColor: Theme.fullscreenButtonGlyph
            clearHoverColor: Theme.fullscreenText
        }

        // The rows reach 8px past the header on each side.
        QueueList {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: -8
            Layout.rightMargin: -8
            onDark: true
            showScrollBar: true
            bottomMargin: side.bottomInset
        }
    }
}
