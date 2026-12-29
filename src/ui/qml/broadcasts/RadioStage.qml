import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The top of the Live radio page, across the whole panel in the tuned radio's
// colours: the title, the search by name, the country, and the dial. A search has
// no use for the dial, so the stage folds down to its first row.
Item {
    id: stage

    // Room is left under the dial for the box of stations played last.
    property bool hasRecent: false
    // The page knows whether there is such a box: from then on the height glides.
    property bool settled: false
    // Colour alone above the title: the stage lies under the window's title strip.
    property real topInset: 0

    readonly property bool searching: App.stations.name !== ""
    // High contrast keeps to the system's own few colours.
    readonly property color ink: Theme.highContrast ? Theme.fg : "white"

    height: topInset + (stage.searching ? 76 : stage.hasRecent ? 388 : 366)
    clip: true

    Behavior on height {
        enabled: stage.settled && !Motion.reduced
        NumberAnimation { duration: Motion.radioStageFold; easing: Motion.standard }
    }

    ShaderEffect {
        // Read by the shader, by name.
        property color edge: Theme.highContrast ? Theme.surface : dial.edge
        property color middle: Theme.highContrast ? Theme.surface : dial.middle
        readonly property real topInset: stage.topInset
        readonly property size itemSize: Qt.size(width, height)
        readonly property point glowCentre: Qt.point(width / 2, dial.pictureCentre)
        readonly property size glowRadius: Qt.size(420, 250)

        anchors.fill: parent
        fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/radiostage.frag.qsb"
    }

    RadioDial {
        id: dial

        y: stage.topInset
        width: parent.width
        height: 366
        ink: stage.ink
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
            color: stage.ink
            Accessible.role: Accessible.Heading
        }

        SearchField {
            Layout.fillWidth: true
            Layout.preferredWidth: 264
            Layout.maximumWidth: 264
            Layout.fillHeight: true
            glass: true
            placeholderText: qsTr("Search stations")
            query: App.stations.name
            onQueryCommitted: text => App.stations.find(text)
            onSubmitted: text => App.stations.find(text)
        }

        CountryPicker {
            id: country

            Layout.preferredWidth: 176
            Layout.fillHeight: true
            iconName: "globe"
            ink: stage.ink
            quietInk: stage.ink
            listName: qsTr("Countries")
            Accessible.name: qsTr("Country")
            text: App.stations.countryName
            choices: App.stations.countryChoices
            searchText: App.stations.countrySearch
            background: GlassBox {
                lit: country.hovered
                focused: country.visualFocus
            }
            onSearchEdited: text => App.stations.countrySearch = text
            onChosen: code => App.stations.chooseCountry(code)
        }
    }
}
