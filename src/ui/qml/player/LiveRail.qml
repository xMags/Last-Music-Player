import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The side panel while a radio station plays: the station, then the others to change to.
StationList {
    listHeader: ColumnLayout {
        spacing: 0

        QueueNowPlaying {
            Layout.fillWidth: true
            Layout.bottomMargin: 18
            heading: qsTr("On air")
        }

        PanelHeading {
            Layout.fillWidth: true
            Layout.bottomMargin: 8
            visible: App.liveRadio.hasOthers
            text: App.liveRadio.title
        }
    }
}
