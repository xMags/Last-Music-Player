import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The right rail while a radio station plays: the station, then the ones to change to.
StationList {
    listHeader: ColumnLayout {
        spacing: 0

        RailSectionLabel {
            Layout.fillWidth: true
            Layout.bottomMargin: 16
            text: qsTr("On air")
        }

        QueueNowPlayingHeader {
            Layout.fillWidth: true
            Layout.bottomMargin: 22
        }

        RailSectionLabel {
            Layout.fillWidth: true
            Layout.bottomMargin: 10
            visible: App.liveRadio.stations.count > 0
            text: App.liveRadio.title
        }
    }
}
