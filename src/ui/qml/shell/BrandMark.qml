pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The application logo: five coloured bars. While music plays they ripple
// outward from the middle; paused or idle, and under reduced motion, they stand
// still.
Item {
    id: mark

    property real size: 26
    property bool playing: false

    readonly property bool rippling: playing && !Motion.reduced

    implicitWidth: size
    implicitHeight: size

    component LogoBar: Rectangle {
        id: bar

        // How long after the middle bar this one starts.
        property int delay: 0

        y: (bars.height - height) / 2
        width: 4
        radius: width / 2
        // Full height until its delay has passed and whenever the ripple stops.
        transform: Scale {
            origin.x: bar.width / 2
            origin.y: bar.height / 2
            yScale: squeeze.holding ? 1 : squeeze.value
        }

        // 1 to 0.7 and back, half a ripple each way.
        AmbientBounce {
            id: squeeze

            clock: ripple
            delay: bar.delay
            halfPeriod: Motion.logoRipple / 2
            from: 1
            to: 0.7
            easing: Motion.easeInOut
        }
    }

    // The bars share one clock, so each keeps its delay after the middle one.
    AmbientPhase {
        id: ripple

        running: mark.rippling && Motion.windowShown
        held: Motion.ambientHeld
        period: Motion.logoRipple
    }

    // Drawn on 26 units, the default size, so the bars there sit on whole pixels.
    Item {
        id: bars

        width: 26
        height: 26
        scale: mark.size / width
        transformOrigin: Item.TopLeft

        LogoBar { x: 1; height: 12; color: Theme.brandLogoBlue; delay: 2 * Motion.logoRippleStep }
        LogoBar { x: 6; height: 18; color: Theme.brandLogoViolet; delay: Motion.logoRippleStep }
        LogoBar { x: 11; height: 24; color: Theme.brandLogoPink }
        LogoBar { x: 16; height: 16; color: Theme.brandLogoOrange; delay: Motion.logoRippleStep }
        LogoBar { x: 21; height: 10; color: Theme.brandLogoYellow; delay: 2 * Motion.logoRippleStep }
    }
}
