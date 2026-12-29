import QtQuick
import QtQuick.Shapes
import LastMusicPlayer

// What the full-screen player stands on: slowly moving silk in the cover's colours,
// darkened for the words. A radio station's own colours stand behind it instead, light in
// the middle.
Item {
    id: root

    property url source
    // Of the song, for the cover that stands in for a missing one.
    property string artworkId: ""

    CoverShades {
        id: cover

        source: root.source
        standIn: Theme.placeholderArt(root.artworkId, false)
    }

    SilkPicture {
        // Past every edge, so the picture's soft rim stays out of view.
        anchors.fill: parent
        anchors.margins: -2
        visible: !App.playerBar.live
        look: cover.silk
        radius: 0
        foot: 0
        // Broad folds: fewer than on a card for so wide a cloth.
        folds: 0.82
        // The cloth has no fine detail, and at half size it costs a quarter.
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: Qt.size(Math.ceil(width / 2), Math.ceil(height / 2))
    }

    Rectangle {
        anchors.fill: parent
        visible: !App.playerBar.live
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(0, 0, 0, 0.22) }
            GradientStop { position: 0.55; color: Qt.rgba(0, 0, 0, 0.28) }
            GradientStop { position: 1; color: Qt.rgba(0, 0, 0, 0.5) }
        }
    }

    Shape {
        anchors.fill: parent
        visible: App.playerBar.live
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillGradient: RadialGradient {
                centerX: root.width * 0.34
                centerY: root.height * 0.42
                centerRadius: Math.max(root.width, root.height) * 0.6
                focalX: centerX
                focalY: centerY
                GradientStop { position: 0; color: App.liveRadio.middle }
                GradientStop { position: 1; color: App.liveRadio.edge }
            }
            PathRectangle { width: root.width; height: root.height }
        }
    }

    // Dark enough for white words on every station's colours.
    Rectangle {
        anchors.fill: parent
        visible: App.playerBar.live
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(8 / 255, 10 / 255, 16 / 255, 0.42) }
            GradientStop { position: 1; color: Qt.rgba(8 / 255, 10 / 255, 16 / 255, 0.66) }
        }
    }
}
