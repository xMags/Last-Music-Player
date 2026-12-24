pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A heading over tiles in rows of four, two when narrow. Tiles take their
// width from `tileWidth`.
Column {
    id: root

    required property string title
    property string linkText: ""
    property alias model: tiles.model
    property alias delegate: tiles.delegate

    readonly property int tileSpacing: 12
    readonly property real tileWidth: (width - tileSpacing * (grid.columns - 1)) / grid.columns

    signal linkClicked()

    spacing: 12

    SectionHeader {
        width: parent.width
        title: root.title
        linkText: root.linkText
        onLinkClicked: root.linkClicked()
    }

    Grid {
        id: grid

        width: parent.width
        columns: root.width < 660 ? 2 : 4
        spacing: root.tileSpacing

        Repeater {
            id: tiles
        }
    }
}
