import QtQuick
import QtQuick.Templates as T
import LastMusicPlayer

// The range slider (.slider, styles.css 1449-1495): a 4px track filled with the
// accent up to the value and a round accent handle in a surface ring.
//
// `sourceValue` is the value owned outside (a playback position, a volume). It
// is shown only while the slider is not pressed, so outside updates never move
// the handle under the pointer. `committed` reports the value at release.
//
// `playerStyle` is the player bar's look: no handle except for keyboard focus,
// a track that thickens to 6px while pointed at, and a fill that glides to new
// values. `bubbleText`, when set, shows in a bubble over the pointer; read
// `hoverRatio` (0 to 1) to decide what it says.
//
// The full-screen seek bar recolours the fill and track and uses its own
// thicknesses (at rest, and while pointed at, held or focused).
//
// `waiting` sends a light along the track: what the slider follows has not started, or
// has stopped to load.
//
// `valueText` is the value in words for a screen reader ("1:05 of 3:41"): the
// number alone says little. Name the slider where it is used.
T.Slider {
    id: control

    property real sourceValue: 0
    property bool playerStyle: false
    property bool waiting: false
    property string bubbleText: ""
    property string valueText: ""
    property color fillColor: Theme.accentColor
    property color trackColor: Theme.sliderTrack
    property real trackThickness: 4
    property real engagedTrackThickness: playerStyle ? 6 : 4
    readonly property real hoverRatio: hover.hovered && width > 0 ? Math.max(0, Math.min(1, (mirrored ? width - hover.point.position.x : hover.point.position.x) / width)) : 0
    readonly property bool engaged: hovered || pressed || visualFocus

    signal committed(real value)

    Accessible.description: waiting ? qsTr("Loading") : valueText

    implicitWidth: 200
    implicitHeight: 16
    padding: 0
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : Theme.disabledOpacity

    onPressedChanged: {
        if (!pressed)
            committed(value)
    }

    Binding {
        control.value: control.sourceValue
        when: !control.pressed
        restoreMode: Binding.RestoreNone
    }

    HoverHandler {
        id: hover

        cursorShape: Qt.PointingHandCursor
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
    }

    background: Item {
        implicitWidth: 200
        implicitHeight: 16

        Rectangle {
            id: track

            anchors.verticalCenter: parent.verticalCenter
            width: parent.width
            height: control.engaged ? control.engagedTrackThickness : control.trackThickness
            radius: height / 2
            color: control.trackColor

            Behavior on height {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.controlFade; easing: Motion.ease }
            }

            Rectangle {
                anchors.left: parent.left
                height: parent.height
                radius: parent.radius
                color: control.fillColor
                width: control.position * parent.width
                // Steps back, so the light shows on it too.
                opacity: light.shown ? 0.45 : 1

                Behavior on width {
                    enabled: control.playerStyle && !control.pressed && !Motion.reduced
                    NumberAnimation { duration: Motion.sliderGlide; easing: Motion.water }
                }
                Behavior on opacity {
                    enabled: !Motion.reduced
                    NumberAnimation { duration: light.fadeMs; easing: Motion.ease }
                }
            }

            LoadingLight {
                id: light

                anchors.fill: parent
                running: control.waiting
                color: control.fillColor
            }
        }
    }

    handle: Item {
        x: control.visualPosition * (control.availableWidth - width)
        y: (control.availableHeight - height) / 2
        width: 16
        height: 16
        opacity: control.playerStyle && !control.visualFocus ? 0 : 1

        BoxShadow {
            anchors.fill: parent
            layers: Theme.shadowSliderThumb
            radius: width / 2
        }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: Theme.accentColor
            border.color: Theme.surface
            border.width: control.pressed ? 4 : control.hovered ? 2 : 3

            Behavior on border.width {
                enabled: !Motion.reduced
                NumberAnimation { duration: Motion.sliderThumb; easing: Motion.standard }
            }
        }

        FocusRing {
            shown: control.visualFocus
            controlRadius: width / 2
        }
    }

    SliderBubble {
        anchors.bottom: parent.top
        anchors.bottomMargin: 8
        text: control.bubbleText
        pointerX: hover.point.position.x
        trackWidth: control.width
        shown: hover.hovered && control.bubbleText !== ""
    }
}
