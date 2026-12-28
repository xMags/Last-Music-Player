pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes
import LastMusicPlayer

// The application logo: a guitar pick that is also a play button, with a note
// over two hills. While music plays the note floats up and down; paused or
// idle, and under reduced motion, it stands still.
Item {
    id: mark

    property real size: 26
    property bool playing: false

    readonly property bool floating: playing && !Motion.reduced
    // The outlines are drawn on 512 by 512 units.
    readonly property int viewBoxSize: 512
    // How far the note rises, in the same units.
    readonly property int noteRise: 32

    implicitWidth: size
    implicitHeight: size

    component LogoLayer: Shape {
        width: mark.viewBoxSize
        height: mark.viewBoxSize
        scale: mark.size / mark.viewBoxSize
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
    }

    component LogoPart: ShapePath {
        id: part

        required property string outline

        strokeColor: "transparent"

        PathSvg { path: part.outline }
    }

    AmbientPhase {
        id: floatClock

        running: mark.floating && Motion.windowShown
        held: Motion.ambientHeld
        period: Motion.logoFloat
    }

    AmbientBounce {
        id: rise

        clock: floatClock
        halfPeriod: Motion.logoFloat / 2
        from: 0
        to: -mark.noteRise
        easing: Motion.easeInOut
    }

    // Each part ends a little below the one in front of it: no gap shows between
    // them, and the ones behind don't tint the outer edge.
    LogoLayer {
        LogoPart {
            fillColor: Theme.brandLogoSky
            outline: "M69.7 480.6A83.9 83.9 0 0 1 48.9 448.3A576.7 576.7 0 0 1 48.9 63.7"
                     + "A83.9 83.9 0 0 1 143.3 9.2A576.7 576.7 0 0 1 476.4 201.5A83.9 83.9 0 0 1 476.4 310.5"
                     + "A576.7 576.7 0 0 1 453.3 336A304.6 304.6 0 0 0 69.7 480.6Z"
        }

        LogoPart {
            fillColor: Theme.brandLogoHill
            outline: "M52.4 456.7A331 331 0 0 1 472.4 315.2A576.7 576.7 0 0 1 364 411.6"
                     + "A304.6 304.6 0 0 0 79.3 488.7A83.9 83.9 0 0 1 52.4 456.7Z"
        }

        LogoPart {
            fillColor: Theme.brandLogoFrontHill
            outline: "M60.4 470.1A331 331 0 0 1 391.2 391.7A576.7 576.7 0 0 1 143.3 502.8"
                     + "A83.9 83.9 0 0 1 60.4 470.1Z"
        }
    }

    LogoLayer {
        y: rise.holding ? 0 : rise.value * scale

        LogoPart {
            fillColor: "white"
            fillRule: ShapePath.WindingFill
            outline: "M231.9 300.1A51 51 0 1 1 130 300.1A51 51 0 1 1 231.9 300.1Z"
                     + "M204.6 300.1V116.2C204.6 103.5 215.6 96.2 228.3 99.9C275.6 110.8 310.2 147.2 310.2 198.2"
                     + "C310.2 212.7 306.6 225.5 301.1 236.4C295.7 247.3 281.1 243.7 279.3 232.8"
                     + "C275.6 205.5 261.1 189.1 231.9 183.6V300.1Z"
        }
    }
}
