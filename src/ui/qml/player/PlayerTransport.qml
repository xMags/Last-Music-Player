import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LastMusicPlayer

// The middle of the player bar (.pb-center, styles.css 1386-1447): shuffle,
// previous, the play button, next and repeat 14px apart, and below them the
// seek row (elapsed time, seek bar, total), 4px apart. A radio station has no
// end: it goes without shuffle and repeat, and says that it is live. A podcast
// episode has its speed and moves by seconds instead.
ColumnLayout {
    id: transport

    required property bool idle

    // Play and the skips while nothing is loaded. One solid grey: a faded icon
    // shows its outline through its filling.
    readonly property color idleInk: Qt.tint(Theme.surface, Qt.alpha(Theme.fg, 0.43))

    spacing: 4
    // Playback runs from left to right in every language: the buttons, the
    // seek bar and its times stay as they are.
    LayoutMirroring.enabled: false
    LayoutMirroring.childrenInherit: true

    RowLayout {
        Layout.alignment: Qt.AlignHCenter
        spacing: 14

        SpeedButton {
            visible: App.playerBar.episode
        }

        IconButton {
            visible: !App.playerBar.live && !App.playerBar.episode
            Accessible.name: qsTr("Shuffle")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Shuffle")
            ToolTip.delay: 500
            iconName: "player-shuffle"
            iconSize: 18
            ink: Theme.fg
            active: App.playerBar.shuffle
            onClicked: App.playerBar.toggleShuffle()
        }

        IconButton {
            id: back

            visible: App.playerBar.episode
            Accessible.name: qsTr("Back %n second(s)", "", App.playerBar.backSeconds)
            ToolTip.visible: hovered
            ToolTip.text: Accessible.name
            ToolTip.delay: 500
            iconName: "seconds-back"
            iconSize: 22
            onClicked: App.playerBar.skipBack()

            SkipSecondsText {
                seconds: App.playerBar.backSeconds
                iconSize: back.iconSize
                color: back.lit ? Theme.fg : Theme.fgSecondary
            }
        }

        IconButton {
            visible: !App.playerBar.episode
            Accessible.name: qsTr("Previous")
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Previous")
            ToolTip.delay: 500
            iconName: "skip-back"
            iconSize: 24
            ink: transport.idle ? transport.idleInk : Theme.fg
            enabled: !transport.idle
            opacity: 1
            onClicked: App.playerBar.previous()
        }

        PlayButton {
            playing: App.playerBar.playing
            ink: transport.idle ? transport.idleInk : Theme.fg
            enabled: !transport.idle
            opacity: 1
            Accessible.name: App.playerBar.playing ? qsTr("Pause") : qsTr("Play")
            ToolTip.visible: hovered
            ToolTip.text: App.playerBar.playing ? qsTr("Pause") : qsTr("Play")
            ToolTip.delay: 500
            onClicked: App.playerBar.togglePlay()
        }

        IconButton {
            id: ahead

            visible: App.playerBar.episode
            Accessible.name: qsTr("Ahead %n second(s)", "", App.playerBar.aheadSeconds)
            ToolTip.visible: hovered
            ToolTip.text: Accessible.name
            ToolTip.delay: 500
            iconName: "seconds-ahead"
            iconSize: 22
            onClicked: App.playerBar.skipAhead()

            SkipSecondsText {
                seconds: App.playerBar.aheadSeconds
                iconSize: ahead.iconSize
                color: ahead.lit ? Theme.fg : Theme.fgSecondary
            }
        }

        IconButton {
            Accessible.name: App.playerBar.episode ? qsTr("Next episode") : qsTr("Next")
            ToolTip.visible: hovered
            ToolTip.text: Accessible.name
            ToolTip.delay: 500
            iconName: "skip-fwd"
            iconSize: App.playerBar.episode ? 18 : 24
            ink: transport.idle ? transport.idleInk : Theme.fg
            enabled: !transport.idle
            opacity: 1
            onClicked: App.playerBar.next()
        }

        IconButton {
            // The title says the mode (player.ts 2309).
            readonly property string label: App.playerBar.repeatMode === 2 ? qsTr("Repeat one")
                : App.playerBar.repeatMode === 1 ? qsTr("Repeat all") : qsTr("Repeat off")

            visible: !App.playerBar.live && !App.playerBar.episode
            Accessible.name: label
            ToolTip.visible: hovered
            ToolTip.text: label
            ToolTip.delay: 500
            iconName: "player-repeat"
            iconSize: 18
            ink: Theme.fg
            active: App.playerBar.repeatMode !== 0
            onClicked: App.playerBar.cycleRepeat()

            // Repeat one: a small "1" over the glyph.
            AppText {
                anchors.centerIn: parent
                topPadding: 1
                visible: App.playerBar.repeatMode === 2
                text: "1"
                font: Theme.repeatBadge
                color: Theme.accentColor
            }
        }
    }

    LiveLine {
        Layout.alignment: Qt.AlignHCenter
        Layout.fillWidth: false
        Layout.maximumWidth: transport.width
        visible: App.playerBar.live
    }

    // .pb-seek: gap 12px. Kept in place but hidden while idle.
    RowLayout {
        Layout.fillWidth: true
        visible: !App.playerBar.live
        spacing: 12
        opacity: transport.idle ? 0 : 1
        enabled: !transport.idle

        AppText {
            Layout.minimumWidth: 32
            horizontalAlignment: Text.AlignHCenter
            text: App.playerBar.elapsedText
            font: Theme.playerTime
            color: Theme.fgTertiary
        }

        AppSlider {
            id: seek

            Layout.fillWidth: true
            // Nowhere to seek to until the length is known; it looks the same.
            enabled: App.playerBar.totalSeconds > 0
            opacity: 1
            playerStyle: true
            Accessible.name: qsTr("Seek")
            waiting: App.playerBar.waiting
            valueText: App.playerBar.seekText
            sourceValue: App.playerBar.progress
            bubbleText: App.playerBar.seekLabelAt(seek.hoverRatio)
            // The song follows the drag; the bar ignores playback while held.
            onMoved: App.playerBar.seekToRatio(seek.value)
        }

        AppText {
            Layout.minimumWidth: 32
            horizontalAlignment: Text.AlignHCenter
            text: App.playerBar.totalText
            font: Theme.playerTime
            color: Theme.fgTertiary
        }
    }
}
