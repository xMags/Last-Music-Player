pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The picture of a card, and how every card answers the pointer: it rises, the shadow
// deepens, the picture zooms a touch inside its frame and a light follows the
// pointer over it (styles.css 564-624, motion.css 357-374); a press ripples.
// Put the picture inside. Text belongs beside the frame, not in it: the clip
// is a layer, where text blurs.
Item {
    id: frame

    // The card is hovered, and where the pointer is over this frame.
    required property bool hovered
    required property point pointerAt
    property real radius: Theme.radiusXl
    // A shadow under the frame: always, only while hovered, or never (a
    // see-through card, which would show it).
    property bool shadowed: true
    property bool shadowAtRest: true
    // The picture runs past the corners, so it is cut to them at rest too.
    // Otherwise the clip is a layer only while zoomed, and the picture (which
    // may carry a glyph) is drawn directly, and sharp, the rest of the time.
    property bool overflows: false
    property alias zoomOrigin: zoom.transformOrigin
    default property alias picture: art.data
    // What a card has over its picture rises along, with `transform: frame.rise`.
    property HoverRise rise: HoverRise { lifted: frame.lifted }
    // A disabled card stays hovered, but does not answer.
    readonly property bool lifted: hovered && enabled

    transform: frame.rise

    onLiftedChanged: {
        if (frame.lifted)
            sheen.active = true
    }

    HoverShadow {
        anchors.fill: parent
        visible: frame.shadowed
        shownAtRest: frame.shadowAtRest
        lifted: frame.lifted
        radius: frame.radius
    }

    RoundedClip {
        anchors.fill: parent
        radius: frame.overflows || zoom.scale > 1 ? frame.radius : 0

        Item {
            id: zoom

            anchors.fill: parent
            scale: frame.lifted && !Motion.reduced ? 1.045 : 1
            transformOrigin: Item.Center

            Behavior on scale {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.cardZoom; easing: Motion.standard }
            }

            Item {
                id: art

                anchors.fill: parent
            }

            // Made on the first hover and kept.
            Loader {
                id: sheen

                anchors.fill: parent
                active: false
                sourceComponent: CardSheen {
                    radius: frame.radius
                    pointerAt: frame.pointerAt
                    shown: frame.lifted
                }
                onLoaded: (sheen.item as CardSheen).lit = true
            }
        }
    }

    // A picture or a gradient: light water on it.
    PressRipple {
        radius: frame.radius
        surfaceColor: "black"
    }
}
