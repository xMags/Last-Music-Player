pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// The tuner of the Live radio page (App.stations.stops): a radio for each kind of
// station on a scale, the tuned one large in the middle over a button that plays it.
// A click on a neighbour, a drag, a sideways wheel or the arrow keys turn it. It goes
// round where there are enough stops to fill every place that shows one, and ends at
// both sides where there are not.
Item {
    id: dial

    required property color ink

    // The colours of the radio the dial is on, faded to each new pair.
    property color edge: dial.shownStop ? dial.shownStop.edge : "transparent"
    property color middle: dial.shownStop ? dial.shownStop.middle : "transparent"
    readonly property real pictureCentre: 176

    // The stop in the middle, in stops from the first; between two while it turns. It
    // counts on past the last stop when the dial goes round.
    property real position: 0
    // Where it comes to rest.
    property int destination: 0
    // The colours are there from the start and fade from then on.
    property bool coloured: false

    readonly property real pixel: 1 / Math.max(1, Screen.devicePixelRatio)
    // Whole pixels, so that the scale and the radios are sharp at rest.
    readonly property real tickGap: Math.round(18 / dial.pixel) * dial.pixel
    readonly property real stopGap: dial.tickGap * 10
    readonly property real centre: Math.round(width / 2 / dial.pixel) * dial.pixel
    // Read from right to left, the next stop is on the left.
    readonly property int direction: Direction.mirrored ? -1 : 1

    readonly property int count: stops.count
    // How far from the middle a radio has faded out, in stops.
    readonly property real visibleTo: 3.9
    // A stop changes sides out of sight: beyond the edge, or where it has faded out.
    readonly property bool goesRound: dial.count >= Math.min(width / dial.stopGap + 1, 2 * dial.visibleTo)
    // Under a drag the nearest stop already lends the stage its name and colours.
    readonly property int shownIndex: dial.stopAt(drag.active ? Math.round(dial.position) : dial.destination)
    readonly property RadioStop shownStop: dial.count > 0 ? stops.itemAt(dial.shownIndex) as RadioStop : null

    readonly property int dragThreshold: 6
    readonly property int smallestWheelStep: 12

    function stopAt(place: int): int {
        return dial.count > 0 ? ((place % dial.count) + dial.count) % dial.count : 0
    }

    // How far a stop is from the middle, the short way round.
    function distanceOf(stop: int): real {
        if (!dial.goesRound)
            return stop - dial.position
        const half = dial.count / 2
        const turned = stop - dial.position + half
        return turned - Math.floor(turned / dial.count) * dial.count - half
    }

    function turnTo(place: int) {
        dial.destination = dial.goesRound ? place : Math.max(0, Math.min(dial.count - 1, place))
        if (Motion.reduced) {
            dial.position = dial.destination
        } else {
            glide.to = dial.destination
            glide.restart()
        }
        App.stations.tune(dial.stopAt(dial.destination))
    }

    function step(by: int) {
        dial.turnTo(dial.destination + by)
    }

    // Stands on the tuned stop at once.
    function settle() {
        glide.stop()
        dial.destination = App.stations.tuned
        dial.position = App.stations.tuned
    }

    Component.onCompleted: dial.settle()
    // Another country has other stops.
    onCountChanged: dial.settle()
    onShownStopChanged: Qt.callLater(() => dial.coloured = true)

    Behavior on edge {
        enabled: dial.coloured && !Motion.reduced
        ColorAnimation { duration: Motion.radioColours; easing: Motion.ease }
    }
    Behavior on middle {
        enabled: dial.coloured && !Motion.reduced
        ColorAnimation { duration: Motion.radioColours; easing: Motion.ease }
    }

    Keys.onLeftPressed: dial.step(-dial.direction)
    Keys.onRightPressed: dial.step(dial.direction)

    Connections {
        target: App.stations

        // Tuned from elsewhere.
        function onChanged() {
            if (dial.stopAt(dial.destination) !== App.stations.tuned)
                dial.settle()
        }
    }

    NumberAnimation {
        id: glide

        target: dial
        property: "position"
        duration: Motion.radioGlide
        easing: Motion.radioTurn
    }

    DragHandler {
        id: drag

        property real start: 0

        target: null
        yAxis.enabled: false
        dragThreshold: dial.dragThreshold
        cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        onActiveChanged: {
            if (active) {
                glide.stop()
                start = dial.position
            } else {
                dial.turnTo(Math.round(dial.position))
            }
        }
        onActiveTranslationChanged: {
            if (!active)
                return
            const place = start - activeTranslation.x * dial.direction / dial.stopGap
            dial.position = dial.goesRound ? place : Math.max(-0.4, Math.min(dial.count - 0.6, place))
        }
    }

    // One stop at a time: a touchpad sends many small steps for one push.
    WheelHandler {
        orientation: Qt.Horizontal
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => {
            const sideways = event.angleDelta.x
            if (Math.abs(sideways) < Math.max(dial.smallestWheelStep, Math.abs(event.angleDelta.y))) {
                event.accepted = false
                return
            }
            if (!wheelRest.running) {
                wheelRest.start()
                dial.step(sideways < 0 ? dial.direction : -dial.direction)
            }
        }
    }

    Timer {
        id: wheelRest

        interval: 220
    }

    RadioWaves {
        x: dial.centre - width / 2
        y: dial.pictureCentre - height / 2
        color: Theme.highContrast ? dial.ink : dial.middle
        running: App.stations.onAir
    }

    // In a layer of their own: behind the dial itself, its drag would take their clicks.
    Item {
        anchors.fill: parent

        Repeater {
            id: stops

            model: App.stations.stops

            RadioStop {
                id: stop

                required property int index

                readonly property real away: dial.distanceOf(stop.index)

                distance: Math.abs(stop.away)
                visibleTo: dial.visibleTo
                ink: dial.ink
                x: dial.centre + stop.away * dial.stopGap * dial.direction - width / 2
                y: 72
                z: -Math.round(distance)
                onClicked: dial.turnTo(Math.round(dial.position + stop.away))
            }
        }
    }

    RadioPlayButton {
        x: Math.round(dial.centre - width / 2)
        y: 279
        text: dial.shownStop ? dial.shownStop.name : ""
        ink: Theme.highContrast ? Theme.accentInk : dial.edge
        playing: App.stations.onAir
        enabled: App.stations.found.count > 0
        onClicked: App.stations.toggleTuned()
    }

    ShaderEffect {
        // Read by the shader, by name.
        readonly property color ink: dial.ink
        readonly property size itemSize: Qt.size(width, height)
        readonly property real origin: dial.centre - dial.position * dial.stopGap * dial.direction
        readonly property real gap: dial.tickGap

        y: 330
        width: parent.width
        height: 14
        fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/radioscale.frag.qsb"
    }

    // The needle, with a faint ring around it.
    Rectangle {
        x: dial.centre - width / 2 + 1
        y: 322
        width: 12
        height: 28
        radius: 6
        color: Qt.alpha(dial.ink, 0.22)

        Rectangle {
            anchors.centerIn: parent
            width: 4
            height: 20
            radius: 2
            color: dial.ink
        }
    }
}
