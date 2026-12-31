import QtQuick
import LastMusicPlayer

// The panel at the window's end (App.layout.panel), a part of the window frame like the
// sidebar: the page ends where it begins. It shows the queue with the history beside it,
// the lyrics, or the devices; while a radio station plays, the stations take the place of
// queue and lyrics.
GlassSurface {
    id: panel

    // The strip at the top that holds the window's own buttons.
    property int titleStrip: 0

    readonly property bool open: App.layout.panel !== ShellLayoutViewModel.Closed
    // How far it has come in: 0 is out of sight, 1 all of it.
    property real reach: open ? 1 : 0
    // At start-up it is there at once.
    property bool slides: false

    // What it shows, also while it slides away.
    property int content: ShellLayoutViewModel.Queue
    property bool wasOpened: false

    readonly property bool showsConnect: content === ShellLayoutViewModel.Connect
    readonly property bool showsStation: !showsConnect && App.playerBar.live
    readonly property bool showsLyrics: content === ShellLayoutViewModel.Lyrics && !showsStation
        && !App.playerBar.episode
    readonly property bool showsQueue: !showsConnect && !showsStation && !showsLyrics
    readonly property bool hasTabs: showsQueue || showsStation
    readonly property bool showsHistory: hasTabs && App.layout.queueTab === ShellLayoutViewModel.History

    function followLayout() {
        if (!panel.open)
            return
        panel.content = App.layout.panel
        panel.wasOpened = true
    }

    visible: reach > 0
    Component.onCompleted: {
        panel.followLayout()
        Qt.callLater(() => panel.slides = true)
    }

    Connections {
        target: App.layout

        function onPanelChanged() {
            panel.followLayout()
        }
    }

    Behavior on reach {
        enabled: panel.slides && !Motion.reduced
        NumberAnimation { duration: Motion.segmentGlide; easing: Motion.segment }
    }

    // A page that reaches behind it takes no clicks, no hover and no wheel there.
    HoverHandler { blocking: true }

    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    Rectangle {
        anchors.left: parent.left
        width: 1
        height: parent.height
        color: Theme.divider
    }

    // Made only while open: it is rarely shown.
    Loader {
        anchors.fill: parent
        anchors.topMargin: panel.titleStrip
        anchors.bottomMargin: 16
        active: panel.visible && panel.showsConnect

        sourceComponent: ConnectPanel {
            onCloseRequested: App.layout.closeConnect()
        }
    }

    Loader {
        anchors.fill: parent
        anchors.topMargin: panel.titleStrip
        active: panel.visible && panel.showsLyrics

        source: "../player/LyricsRail.qml"
    }

    SegmentedControl {
        id: tabs

        x: 24
        y: panel.titleStrip + 8
        width: panel.width - 2 * 24
        visible: panel.hasTabs
        choices: [panel.showsStation ? qsTr("Stations") : qsTr("Up Next"), qsTr("History")]
        currentIndex: App.layout.queueTab
        // A song sent to the queue lands on the Up Next half.
        Component.onCompleted: App.effects.addQueueTarget(tabs, 0.25, 1)
        onActivated: index => App.layout.queueTab = index
    }

    // Rows go under the player bar's edge; the space after the last is inside the scroll.
    Item {
        id: body

        x: 24
        y: tabs.y + tabs.height + 16
        width: panel.width - 2 * 24
        height: panel.height - y
        visible: panel.hasTabs

        // Stays, so that a playing queue keeps its place.
        Loader {
            anchors.fill: parent
            active: panel.wasOpened && App.queueRail.hasTrack
            visible: panel.showsQueue && !panel.showsHistory

            source: "../player/QueueRail.qml"
        }

        // Its rows reach 8px past the text on both sides, as those of the queue.
        Loader {
            anchors.fill: parent
            anchors.leftMargin: -8
            anchors.rightMargin: -8
            active: panel.visible && panel.showsStation && !panel.showsHistory

            source: "../player/LiveRail.qml"
        }

        SidePanelNote {
            visible: panel.showsQueue && !panel.showsHistory && !App.queueRail.hasTrack
            text: qsTr("No songs up next")
        }

        Loader {
            anchors.fill: parent
            active: panel.visible && panel.showsHistory

            source: "../player/HistoryPanel.qml"
        }
    }
}
