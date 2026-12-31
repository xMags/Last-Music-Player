pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The welcome flow's second step: a search and the artists to follow, the suggested ones
// until something is searched for.
Column {
    id: step

    readonly property string query: App.welcome.artistQuery.trim()
    readonly property bool searching: query !== ""
    // Artists that join while the step shows pop in.
    property bool settled: false

    readonly property string message: {
        if (!step.searching)
            return App.welcome.busy && App.welcome.artists.length === 0 ? qsTr("Loading artists…") : ""
        if (App.welcome.searchStatus === "loading")
            return App.welcome.searchResults.length === 0 ? qsTr("Loading artists…") : ""
        if (App.welcome.searchStatus === "error")
            return qsTr("The search did not work. Try again.")
        return App.welcome.searchResults.length === 0 ? qsTr("No artists found for “%1”.").arg(step.query) : ""
    }

    spacing: 30

    onVisibleChanged: settled = false

    Timer {
        interval: 600
        running: step.visible && artists.model.count > 0
        onTriggered: step.settled = true
    }

    SearchField {
        width: parent.width
        placeholderText: qsTr("Search for an artist")
        query: App.welcome.artistQuery
        onQueryEdited: text => App.welcome.artistQuery = text
    }

    // Why no artist has to be picked.
    Rectangle {
        width: parent.width
        height: notice.implicitHeight + 2 * 14
        visible: App.welcome.notice !== ""
        radius: Theme.radiusLg
        color: Theme.mixSrgb(Theme.accentColor, Theme.surface, 0.07)

        RowLayout {
            id: notice

            x: 16
            y: 14
            width: parent.width - 2 * 16
            spacing: 12

            Icon {
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: 2
                name: "info"
                size: 16
                color: Theme.accentColor
            }

            AppText {
                Layout.fillWidth: true
                text: App.welcome.notice
                font: Theme.welcomeNotice
                color: Theme.fgSecondary
                wrapMode: Text.Wrap
            }
        }
    }

    AppText {
        width: parent.width
        visible: text !== ""
        topPadding: 40
        horizontalAlignment: Text.AlignHCenter
        text: step.message
        font: Theme.welcomeEmpty
        color: Theme.fgSecondary
        wrapMode: Text.Wrap
    }

    KeyedList {
        id: artists

        rows: step.searching ? App.welcome.searchResults : App.welcome.artists
    }

    Grid {
        id: crowd

        readonly property real cardWidth: (width - (columns - 1) * columnSpacing) / columns

        width: parent.width
        columns: Math.max(1, Math.floor((width + columnSpacing) / (132 + columnSpacing)))
        columnSpacing: 20
        rowSpacing: 28

        Repeater {
            model: artists.model

            WelcomeArtistCard {
                required property string key

                width: crowd.cardWidth
                artist: artists.byKey[key]
                popsIn: step.settled
            }
        }
    }
}
