pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import LastMusicPlayer

// A collection's cover (playlist-art.ts): a 2x2 collage of song covers, a
// mix's silk, or one cover with its placeholder behind it. `plain` draws only the placeholder's
// colours (the header's tint).
Item {
    id: cover

    // "image", "collage" or "silk".
    property string coverStyle: "image"
    property url source
    property silkLook silk
    property string artworkId: ""
    // Shown for one cover that is missing, as in ArtTile.
    property url standIn
    property var collage: []
    property real radius: 12
    property bool plain: false
    property alias person: single.person
    // The owner is still loading; an empty `source` is not known yet.
    property bool pending: false
    // It shows what it is meant to: its picture is there, or there is none to wait for.
    readonly property bool ready: coverStyle !== "image" || single.loaded || single.pictureMissing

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

    Loader {
        anchors.fill: parent
        active: cover.coverStyle === "silk"
        sourceComponent: SilkPicture {
            look: cover.silk
            radius: cover.radius
            foot: 0
        }
    }

    ArtTile {
        id: single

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
