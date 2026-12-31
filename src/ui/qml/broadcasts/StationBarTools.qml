import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// What the bar over the scrolled Live radio page offers: the kind of station, the country
// and the way to the search.
RowLayout {
    id: tools

    signal searchRequested()

    spacing: 10

    AppSelect {
        implicitHeight: 36
        // Long lists stay inside the window.
        popup.margins: 12
        visible: App.stations.name === "" && App.stations.stops.count > 0
        model: App.stations.stops.names
        currentIndex: App.stations.tuned
        Accessible.name: qsTr("Kind of station")
        onActivated: index => App.stations.tune(index)
    }

    StationCountryPicker {
        implicitWidth: 160
        implicitHeight: 36
        radius: Theme.radiusMd
    }

    RoundAction {
        iconName: "browse"
        toolTip: qsTr("Search stations")
        Accessible.name: qsTr("Search stations")
        onClicked: tools.searchRequested()
    }
}
