import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LastMusicPlayer

// The player bar (index.html 109-142; styles.css 1344-1448): the current song
// on the left, the transport and seek bar in the middle (at most 500px wide),
// the timer, lyrics, queue, full screen and volume on the right. Three columns of
// 300px, flexible and 300px, 20px apart, 24px from the edges; at 899px and below the
// columns become (180px or more, 1 part), (the rest, 1.5 parts), 264px.
// With no song loaded the seek row and the like and share buttons hide and
// skipping is greyed out.
GlassSurface {
    id: bar

    readonly property bool idle: !App.playerBar.hasTrack
    readonly property bool narrow: App.layout.sidebarCollapsed
    readonly property real inner: width - 2 * 24 - 2 * 20
    readonly property real sideWidth: narrow ? 264 : 300
    readonly property real leftWidth: narrow ? Math.max(180, (inner - sideWidth) / 2.5) : 300
    // Where the middle column starts, from the edge the song stands at.
    readonly property real centreStart: 24 + leftWidth + 20

    // border-top: 1px solid divider
    Rectangle {
        width: parent.width
        height: 1
        color: Theme.divider
    }

    PlayerTrackBlock {
        id: track

        x: Direction.place(24, width, bar.width)
        width: bar.leftWidth
        anchors.verticalCenter: parent.verticalCenter
        idle: bar.idle
    }

    PlayingSongMenu {
        anchors.fill: track
    }

    PlayerTransport {
        id: transport

        readonly property real startX: bar.centreStart + (centreWidth - width) / 2

        x: Direction.place(startX, width, bar.width)
        width: Math.min(500, centreWidth)
        anchors.verticalCenter: parent.verticalCenter
        idle: bar.idle

        readonly property real centreWidth: bar.inner - bar.leftWidth - bar.sideWidth
    }

    // The playing song's quality, just after the song's buttons, in the room
    // the centred transport leaves; it fades out when that room is too small.
    QualityBadge {
        id: qualityBadge

        readonly property bool fits: bar.centreStart + implicitWidth <= transport.startX - 12

        x: Direction.place(bar.centreStart, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        text: !bar.idle && fits ? App.playerBar.quality : ""
        detail: App.playerBar.qualityDetail
        onSettingsRequested: App.navigator.openSettings("playback")
    }

    RowLayout {
        x: Direction.place(bar.width - 24 - width, width, bar.width)
        anchors.verticalCenter: parent.verticalCenter
        spacing: bar.narrow ? 4 : 8

        SleepTimerButton {
            compact: bar.narrow
        }

        // Neither a station nor an episode has lyrics.
        PlayerBarButton {
            readonly property bool isShown: App.layout.panel === ShellLayoutViewModel.Lyrics

            visible: !App.playerBar.live && !App.playerBar.episode
            iconName: "player-lyrics"
            opened: isShown
            label: qsTr("Lyrics")
            onClicked: App.layout.openPanel(isShown ? ShellLayoutViewModel.Closed : ShellLayoutViewModel.Lyrics)
        }

        // With a station playing the queue button opens saved stations, then the panel.
        PlayerBarButton {
            id: queueButton

            readonly property bool opensStations: App.playerBar.live && App.capabilities.playStations
            // The panel falls back to the queue, or the station, where there are no lyrics.
            readonly property bool isShown: App.layout.panel === ShellLayoutViewModel.Queue
                || (App.layout.panel === ShellLayoutViewModel.Lyrics && (App.playerBar.live || App.playerBar.episode))

            label: App.playerBar.live ? App.liveRadio.title : qsTr("Queue")
            iconName: App.playerBar.live ? "player-radio" : "player-queue"
            active: opensStations && App.navigator.currentKind === Route.Stations
            opened: isShown
            onClicked: {
                if (!opensStations || !App.stations.openSaved())
                    App.layout.openPanel(isShown ? ShellLayoutViewModel.Closed : ShellLayoutViewModel.Queue)
            }
            // Where a song sent to the queue lands while the side panel is shut.
            Component.onCompleted: App.effects.addQueueTarget(queueButton, 0.5, 0)

            // Similar songs will follow the queue.
            Rectangle {
                x: Direction.place(parent.width - width + 2, width, parent.width)
                y: -1
                width: 16
                height: 16
                radius: width / 2
                visible: App.queueRail.autoplayOffered && App.queueRail.autoplayOn && !App.queueRail.autoplayPaused
                color: Theme.accentColor

                Icon {
                    anchors.centerIn: parent
                    name: "infinity-strong"
                    size: 13
                    color: Theme.accentInk
                }
            }
        }

        PlayerBarButton {
            id: castButton

            label: App.playerBar.remote ? qsTr("Playing on %1").arg(App.playerBar.playingOn)
                : App.cast.active ? qsTr("Casting to %1").arg(App.cast.deviceName)
                : qsTr("Connect to a device")

            // Offered where this PC can cast (Account mode), and while music
            // is cast or plays on another device, so it can be brought back.
            // The other modes can do neither, so their panel would hold only
            // this PC.
            readonly property bool offered: App.capabilities.castToDevices || App.cast.active || App.playerBar.remote

            // An open panel closes with the button (the source changed).
            onOfferedChanged: {
                if (!offered)
                    App.layout.closeConnect()
            }

            visible: offered
            iconName: "player-devices"
            active: App.cast.active || App.playerBar.remote
            opened: App.layout.panel === ShellLayoutViewModel.Connect
            onClicked: App.layout.toggleConnect()
        }

        PlayerBarButton {
            label: qsTr("Full screen")
            iconName: "player-fullscreen"
            onClicked: App.fullscreen.openPlayer()
        }

        VolumeButton {}
    }
}
