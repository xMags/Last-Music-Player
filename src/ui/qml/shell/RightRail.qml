import QtQuick
import LastMusicPlayer

// The queue rail (index.html 98-105; styles.css 1176-1221): the "Up Next" /
// "Lyrics" tab strip and the area below it: the Up Next list, or lyrics
// once they exist. A podcast episode has no lyrics, so Up Next stands in for
// them. A radio station has neither: the rail then holds the station and others
// to change to. The shell places it as a column or over the
// content.
GlassSurface {
    id: rail

    // 0: Up Next, 1: Lyrics.
    // Shown from App.layout.railTab; a press writes there, never here, so
    // the rail keeps following the shared setting.
    property int tab: 0

    readonly property int shownTab: App.playerBar.episode ? 0 : tab
    readonly property bool showsRadio: App.playerBar.live && !App.layout.connectOpen
    readonly property bool showsSong: !App.playerBar.live && !App.layout.connectOpen

    // padding: 8px 0 16px; the tab strip has margin 0 24px 24px.
    // Connect holds the column in place of the tabs while it is open.
    // Made only while open: it is rarely shown.
    Loader {
        anchors.fill: parent
        anchors.topMargin: 8
        anchors.bottomMargin: 16
        active: App.layout.connectOpen
        visible: active

        sourceComponent: Component {
            ConnectPanel {
                onCloseRequested: App.layout.closeConnect()
            }
        }
    }

    // Its rows reach 8px past the text on both sides, as those of the queue.
    Loader {
        anchors.fill: parent
        anchors.leftMargin: 24 - 8
        anchors.rightMargin: 24 - 8
        anchors.topMargin: 16
        active: rail.showsRadio
        visible: active

        source: "../player/LiveRail.qml"
    }

    SegmentedControl {
        id: tabs

        visible: rail.showsSong

        x: 24
        y: 8
        width: rail.width - 2 * 24
        choices: [qsTr("Up Next"), qsTr("Lyrics")]
        // A song sent to the queue lands on the Up Next half.
        Component.onCompleted: App.effects.addQueueTarget(tabs, 0.25, 1)
        currentIndex: rail.shownTab
        unavailableIndex: App.playerBar.episode ? 1 : -1
        onActivated: index => App.layout.railTab = index
    }

    // .right-scroll: the rest of the rail, padding 0 24px 16px. Up Next
    // shows the queue; Lyrics shows the lyrics alone.
    Item {
        id: body

        visible: rail.showsSong

        x: 24
        y: tabs.y + tabs.height + 24
        width: rail.width - 2 * 24
        // Down to the rail's bottom edge (the player bar's top), so rows go
        // under the bar's edge; the rail's 16px padding below is space after
        // the last row inside the scroll (QueueList's bottomMargin), and the
        // idle panels keep it as a margin of their own.
        height: rail.height - y

        // Keep a playing queue's scroll position between tabs. Before the
        // first song, even the queue's header and drag controls can wait.
        Loader {
            anchors.fill: parent
            anchors.bottomMargin: App.queueRail.hasTrack ? 0 : 16
            visible: rail.shownTab === 0
            source: App.queueRail.hasTrack ? "../player/QueueRail.qml" : "../player/QueueIdlePanel.qml"
        }

        // Made only while its tab is chosen.
        Loader {
            anchors.fill: parent
            active: rail.shownTab === 1
            visible: active

            source: "../player/LyricsRail.qml"
        }
    }
}
