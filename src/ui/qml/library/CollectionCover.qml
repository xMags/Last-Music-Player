pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import LastMusicPlayer

// A collection's cover (playlist-art.ts): a 2x2 collage of song covers, or one
// cover with its placeholder behind it. `plain` draws only the placeholder's
// colours (the header's tint).
Item {
    id: cover

    // "image" or "collage".
    property string coverStyle: "image"
    property url source
    property string artworkId: ""
    // Shown for one cover that is missing, as in ArtTile.
    property url standIn
    property var collage: []
    property real radius: 12
    property bool plain: false
    // The owner is still loading; an empty `source` is not known yet.
    property bool pending: false

    Item {
        anchors.fill: parent
        visible: cover.coverStyle === "collage"
        layer.enabled: visible
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: collageMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1.0
        }

        GridLayout {
            anchors.fill: parent
            columns: 2
            rowSpacing: 0
            columnSpacing: 0

            Repeater {
                model: cover.coverStyle === "collage" ? cover.collage : []

                ArtTile {
                    required property url modelData

                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    radius: 0
                    source: modelData
                    artworkId: cover.artworkId
                    bare: true
                }
            }
        }
    }

    ArtTile {
        anchors.fill: parent
        visible: cover.coverStyle === "image"
        radius: cover.radius
        source: cover.source
        standIn: cover.standIn
        pending: cover.pending
        artworkId: cover.artworkId
        bare: cover.plain
    }

    Rectangle {
        id: collageMask

        anchors.fill: parent
        radius: cover.radius
        visible: false
        layer.enabled: true
    }
}
