import QtQuick
import QtQuick.Effects
import QtQuick.Shapes
import LastMusicPlayer

// The full-screen player's backdrop (.fs-bg, styles.css 2112-2120): the
// cover, 60px larger than the player on every side and scaled to 110%,
// heavily blurred, more saturated and darkened to 42% brightness. Without a
// cover (or until it loads) a diagonal gradient from the accent fill to deep
// blue stands in, darkened the same way. A radio station's logo says little when
// blurred: its own colours stand behind it, light in the middle.
Item {
    id: root

    property url source

    // linear-gradient(135deg, accent fill, #1a2340): corner to corner.
    Shape {
        anchors.fill: parent
        visible: !App.playerBar.live && cover.status !== Image.Ready
        preferredRendererType: Shape.CurveRenderer

        ShapePath {
            strokeColor: "transparent"
            fillGradient: LinearGradient {
                x1: root.width / 2 - (root.width + root.height) / 4
                y1: root.height / 2 - (root.width + root.height) / 4
                x2: root.width / 2 + (root.width + root.height) / 4
                y2: root.height / 2 + (root.width + root.height) / 4
                GradientStop { position: 0; color: Theme.accentFill }
                GradientStop { position: 1; color: Theme.fullscreenBackdropEnd }
            }
            PathRectangle { width: root.width; height: root.height }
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

    Item {
        anchors.fill: parent
        anchors.margins: -Theme.fullscreenBackdropInset
        scale: Theme.fullscreenBackdropScale
        visible: !App.playerBar.live && cover.status === Image.Ready

        Image {
            id: cover

            anchors.fill: parent
            source: root.source
            asynchronous: true
            fillMode: Image.PreserveAspectCrop
            // Blurred to a wash, so a small decode is enough.
            sourceSize: Qt.size(256, 256)
            visible: false
        }

        MultiEffect {
            anchors.fill: cover
            source: cover
            blurEnabled: true
            blurMax: Theme.fullscreenBackdropBlur
            blur: 1
            saturation: Theme.fullscreenBackdropSaturation - 1
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: !App.playerBar.live
        color: Theme.fullscreenBackdropDim
    }
}
