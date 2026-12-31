import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The top of the Live radio page, across the whole panel in a soft light of the tuned
// radio's colour, which melts into the page: the title, the search by name, the country,
// and the dial. A search has no use for the dial, so the stage folds down to its first
// row.
Item {
    id: stage

    // Room is left under the dial for the box of stations played last.
    property bool hasRecent: false
    // The page knows whether there is such a box: from then on the height glides.
    property bool settled: false
    // Colour alone above the title: the stage lies under the window's title strip.
    property real topInset: 0

    readonly property bool searching: App.stations.name !== ""

    function focusSearch() {
        search.focusField()
    }

    height: topInset + (stage.searching ? 76 : stage.hasRecent ? 388 : 366)
    clip: true

    Behavior on height {
        enabled: stage.settled && !Motion.reduced
        NumberAnimation { duration: Motion.radioStageFold; easing: Motion.standard }
    }

    ShaderEffect {
        // Read by the shader, by name.
        readonly property color light: dial.middle
        // How much of the page the colour covers behind the radio, and far from it.
        readonly property real nearStrength: Theme.dark ? 0.34 : 0.4
        readonly property real farStrength: Theme.dark ? 0.1 : 0.14
        readonly property size itemSize: Qt.size(width, height)
        readonly property point glowCentre: Qt.point(width / 2, stage.topInset + dial.pictureCentre)
        readonly property size glowRadius: Qt.size(Math.max(420, width * 0.55), 300)

        anchors.fill: parent
        // High contrast keeps to the system's own few colours.
        visible: !Theme.highContrast
        fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/radiostage.frag.qsb"
    }

    RadioDial {
        id: dial

        y: stage.topInset
        width: parent.width
        height: 366
        ink: Theme.fg
        enabled: !stage.searching
        opacity: stage.searching ? 0 : 1
        visible: opacity > 0

        Behavior on opacity {
            enabled: stage.settled && !Motion.reduced
            NumberAnimation { duration: Motion.radioDialFade; easing: Motion.ease }
        }
    }

    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.contentGutter
        anchors.rightMargin: Theme.contentGutter + Theme.contentScrollLane
        y: stage.topInset + 16
        height: 44
        spacing: 10

        AppText {
            Layout.fillWidth: true
            Layout.minimumWidth: implicitWidth
            text: qsTr("Live radio")
            font: Theme.viewTitle
            color: Theme.fg
            Accessible.role: Accessible.Heading
        }

        SearchField {
            id: search

            Layout.fillWidth: true
            Layout.preferredWidth: 264
            Layout.maximumWidth: 264
            Layout.fillHeight: true
            placeholderText: qsTr("Search stations")
            query: App.stations.name
            onQueryCommitted: text => App.stations.find(text)
            onSubmitted: text => App.stations.find(text)
        }

        StationCountryPicker {
            Layout.preferredWidth: 176
            Layout.fillHeight: true
        }
    }
}
