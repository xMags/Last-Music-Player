import QtQuick
import LastMusicPlayer

// The full-screen player, always dark: silk in the cover's colours behind everything, the
// top bar, and the player column. Beside it, when chosen and the window is wider than 900px,
// stand the lyrics or Up Next, straight on the silk. A radio station has its own colours
// behind it, and the stations to change to in a glass panel in their place.
//
// The column glides between the middle of the window and its side as the lyrics come and go.
Rectangle {
    id: player

    // The height of the custom title strip, 0 with the system frame.
    readonly property int titleHeight: App.windowChrome.custom ? Theme.titleBarHeight : 0

    readonly property bool live: App.playerBar.live
    readonly property real stageTop: titleHeight > 0 ? titleHeight + 72 : 84
    readonly property real stageBottom: 44
    readonly property real stageHeight: height - stageTop - stageBottom

    // Songs and episodes. The cover takes the height that the words and controls leave.
    readonly property real wordsHeight: 284
    readonly property real sideStart: width * 0.48
    readonly property real sideEnd: Math.max(32, width * 0.05)
    readonly property real coverSize: Math.max(180, Math.min(620, stageHeight - wordsHeight, sideStart - 2 * 56))
    readonly property real columnWidth: Math.max(340, coverSize) + 2 * body.inset
    // 1 with the lyrics or Up Next beside the column, 0 with the column alone.
    property real sideShare: App.fullscreen.sidePanelShown ? 1 : 0
    readonly property real columnMiddle: width / 2 + (sideStart / 2 + 12 - width / 2) * sideShare

    // Radio.
    readonly property bool stationsShown: live && App.fullscreen.stationsShown
    readonly property real gap: Math.max(32, Math.min(96, width * 0.05))
    readonly property real stationsWidth: Math.max(360, Math.min(500, width * 0.34))
    readonly property real stationWidth: stationsShown
        ? Math.max(0, Math.min(560, width - 2 * 48 - gap - stationsWidth)) : Math.min(620, width * 0.92)
    readonly property real stationStart: stationsShown
        ? (width - stationWidth - gap - stationsWidth) / 2 : (width - stationWidth) / 2
    // The stations stand farther from the column, by a part of the room beside them.
    readonly property real stationsStart: stationStart * 1.3 + stationWidth + gap

    Behavior on sideShare {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.coverFlight; easing: Motion.water }
    }

    color: Theme.fullscreenBackground
    clip: true

    Component.onCompleted: {
        App.effects.fullscreenPlayer = player
        body.focusPlay()
    }

    // Nothing behind the player reacts to the pointer.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
        onWheel: wheel => wheel.accepted = true
    }

    FullscreenBackdrop {
        id: backdrop

        anchors.fill: parent
        source: App.playerBar.artworkUrl
        artworkId: App.playerBar.artworkId
        // What the stations' panel and button blur.
        Component.onCompleted: App.effects.fullscreenBackdrop = backdrop
    }

    // .fs-toolbar: 22px from the top (12px below the custom title strip),
    // 26px from the right, 12px apart.
    Row {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.topMargin: player.titleHeight > 0 ? player.titleHeight + 12 : 22
        anchors.rightMargin: 26
        spacing: 12
        z: 2

        // Picking the chosen one again leaves the player column alone.
        FullscreenButton {
            Accessible.name: qsTr("Lyrics")
            anchors.verticalCenter: parent.verticalCenter
            visible: !player.live && App.fullscreen.panelFits
            enabled: App.fullscreen.hasLyrics
            iconName: "player-lyrics"
            hint: qsTr("Lyrics")
            active: App.fullscreen.lyricsChosen
            onClicked: App.fullscreen.pickLyrics()
        }

        FullscreenButton {
            Accessible.name: qsTr("Up Next")
            anchors.verticalCenter: parent.verticalCenter
            visible: !player.live && App.fullscreen.panelFits
            iconName: "player-queue"
            hint: qsTr("Up Next")
            active: App.fullscreen.queueChosen
            onClicked: App.fullscreen.pickQueue()
        }

        FullscreenTextButton {
            anchors.verticalCenter: parent.verticalCenter
            visible: player.live && App.fullscreen.panelFits && !App.fullscreen.stationsShown
            text: App.liveRadio.title
            onClicked: App.fullscreen.toggleStations()
        }

        SleepTimerButton {
            anchors.verticalCenter: parent.verticalCenter
            fullScreen: true
        }

        FullscreenButton {
            Accessible.name: qsTr("Exit full screen")
            anchors.verticalCenter: parent.verticalCenter
            iconName: "player-fullscreen-exit"
            hint: qsTr("Exit full screen")
            onClicked: App.fullscreen.close()
        }
    }

    FullscreenBody {
        id: body

        width: player.live ? player.stationWidth : player.columnWidth
        x: Direction.place(player.live ? player.stationStart : player.columnMiddle - width / 2, width, player.width)
        y: player.stageTop + (player.stageHeight - height) / 2
        artSize: player.live ? Math.min(380, player.height * 0.42) : player.coverSize
    }

    PlayingSongMenu {
        anchors.fill: body
    }

    // "Go to artist" and the like lead to a page behind the player.
    Connections {
        target: App.navigator

        function onHistoryChanged() {
            App.fullscreen.close()
        }
    }

    FullscreenSidePanel {
        x: Direction.place(player.sideStart, width, player.width)
        y: player.stageTop
        width: player.width - player.sideStart - player.sideEnd
        height: player.height - y
        bottomInset: player.stageBottom
        lyricsTextSize: Math.round(Math.max(26, Math.min(50, player.width * 0.026)))
        visible: !player.live && opacity > 0
        enabled: App.fullscreen.sidePanelShown
        opacity: player.sideShare
    }

    FullscreenStations {
        x: Direction.place(player.stationsStart, width, player.width)
        y: player.stageTop + (player.stageHeight - height) / 2
        visible: player.stationsShown
        width: player.stationsWidth
        height: Math.max(0, Math.min(832, player.stageHeight))
    }
}
