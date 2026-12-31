pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The parts of what a search found, side by side, with a line under the one on show.
ListView {
    id: strip

    readonly property var names: ({
        top: qsTr("Top"),
        songs: qsTr("Songs"),
        artists: qsTr("Artists"),
        albums: qsTr("Albums"),
        playlists: qsTr("Playlists"),
        podcasts: qsTr("Podcasts"),
        stations: qsTr("Stations"),
        uploads: qsTr("Uploads")
    })
    // Set by the first click, so that the line does not slide in with new results.
    property bool glides: false

    implicitHeight: 42
    orientation: ListView.Horizontal
    boundsBehavior: Flickable.StopAtBounds
    interactive: contentWidth > width
    clip: true
    spacing: 26
    model: App.search.tabs
    currentIndex: App.search.tabs.indexOf(App.search.tab)
    highlightFollowsCurrentItem: false
    keyNavigationEnabled: false
    onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)

    highlight: Item {
        x: strip.currentItem?.x ?? 0
        width: strip.currentItem?.width ?? 0
        height: strip.height

        Behavior on x {
            enabled: strip.glides && !Motion.reduced
            NumberAnimation { duration: Motion.segmentGlide; easing: Motion.segment }
        }

        Behavior on width {
            enabled: strip.glides && !Motion.reduced
            NumberAnimation { duration: Motion.segmentGlide; easing: Motion.segment }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 3
            radius: 1.5
            color: Theme.accentColor
        }
    }

    delegate: T.AbstractButton {
        id: tab

        required property string modelData
        required property int index
        readonly property bool selected: ListView.isCurrentItem

        implicitWidth: Math.ceil(name.implicitWidth)
        height: strip.height
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        text: strip.names[modelData]
        Accessible.role: Accessible.PageTab
        Accessible.name: text
        Accessible.selected: selected
        onClicked: {
            strip.glides = true
            App.search.tab = tab.modelData
        }

        HoverHandler { cursorShape: Qt.PointingHandCursor }

        contentItem: AppText {
            id: name

            text: tab.text
            font: Theme.buttonLabel
            color: tab.selected ? Theme.fg : tab.hovered ? Theme.fgSecondary : Theme.fgTertiary
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter

            ColorFade on color {}
        }

        background: FocusRing {
            shown: tab.visualFocus
            controlRadius: 4
            offset: -2 - Theme.focusRingWidth
        }
    }
}
