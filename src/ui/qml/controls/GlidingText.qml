pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One line of large text. Text wider than its place rests at its start, glides slowly to
// its end, rests again and glides back; it fades out at a side it goes on behind. With
// reduced motion it is cut with an ellipsis. Not for text under 20px, which the layer
// for the fade would blur.
Item {
    id: root

    property alias text: label.text
    property alias font: label.font
    property alias color: label.color
    property alias lineHeight: label.lineHeight

    property int restMs: 3000
    property real glideMsPerPixel: 28
    readonly property real fadeWidth: 32

    readonly property real excess: Math.max(0, Math.ceil(label.implicitWidth) - width)
    readonly property bool glides: excess > 0 && width > 0 && !Motion.reduced
    // 0 with the start in view, 1 with the end.
    property real progress: 0

    // A long title starts with its own first letter, in every language of the app.
    readonly property bool startsRight:
        /^[^A-Za-z\u00C0-\u058F\u0900-\uFB1C]*[\u0590-\u08FF\uFB1D-\uFEFC]/.test(root.text)
    readonly property real hiddenBefore: excess * progress
    readonly property real hiddenAfter: excess - hiddenBefore

    function restFromStart() {
        glide.stop()
        root.progress = 0
        if (!root.glides || !Motion.windowShown)
            return
        glide.start()
        if (Motion.ambientHeld)
            glide.pause()
    }

    onTextChanged: root.restFromStart()
    onExcessChanged: root.restFromStart()
    onGlidesChanged: root.restFromStart()
    Component.onCompleted: root.restFromStart()

    implicitWidth: label.implicitWidth
    implicitHeight: label.implicitHeight

    Connections {
        target: Motion

        function onWindowShownChanged() {
            root.restFromStart()
        }

        function onAmbientHeldChanged() {
            if (!glide.running)
                return
            if (Motion.ambientHeld)
                glide.pause()
            else
                glide.resume()
        }
    }

    Item {
        anchors.fill: parent
        layer.enabled: root.glides
        layer.effect: ShaderEffect {
            readonly property real leftHidden: root.startsRight ? root.hiddenAfter : root.hiddenBefore
            readonly property real rightHidden: root.startsRight ? root.hiddenBefore : root.hiddenAfter
            readonly property real leftFade: Math.min(1, leftHidden / root.fadeWidth)
            readonly property real rightFade: Math.min(1, rightHidden / root.fadeWidth)
            readonly property real fadeShare: root.fadeWidth / width

            fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/endfade.frag.qsb"
        }

        AppText {
            id: label

            x: root.startsRight ? root.hiddenBefore - root.excess : -root.hiddenBefore
            width: root.glides ? root.width + root.excess : root.width
            lineHeightMode: Text.FixedHeight
            elide: root.glides ? Text.ElideNone : Text.ElideRight
        }
    }

    SequentialAnimation {
        id: glide

        loops: Animation.Infinite

        PauseAnimation { duration: root.restMs }
        NumberAnimation {
            target: root
            property: "progress"
            to: 1
            duration: root.excess * root.glideMsPerPixel
            easing: Motion.easeInOut
        }
        PauseAnimation { duration: root.restMs }
        NumberAnimation {
            target: root
            property: "progress"
            to: 0
            duration: root.excess * root.glideMsPerPixel
            easing: Motion.easeInOut
        }
    }
}
