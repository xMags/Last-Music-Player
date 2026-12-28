import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The full-screen player's side panel while a radio station plays: the stations to
// change to, and a button that hides them.
FullscreenPanel {
    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.topMargin: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            spacing: 8

            AppText {
                Layout.fillWidth: true
                text: App.liveRadio.title
                font: Theme.nowPlayingTitle
                color: Theme.fullscreenText
                elide: Text.ElideRight
                Accessible.role: Accessible.Heading
            }

            FullscreenButton {
                iconName: "close"
                iconSize: 16
                implicitWidth: 36
                Accessible.name: qsTr("Hide")
                onClicked: App.fullscreen.toggleStations()
            }
        }

        StationList {
            Layout.fillWidth: true
            Layout.fillHeight: true
            onDark: true
        }
    }
}
