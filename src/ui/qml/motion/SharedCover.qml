import QtQuick
import LastMusicPlayer

// The flight layer (flight.ts, cover-morph.ts): a copy of a card's cover grows out of the
// card into the header cover of the page it opened, while the real header cover hides
// (App.coverFlight.landing). The page still rises as the copy flies, so the copy heads for
// where the header cover is at each moment and lands exactly on it.
//
// A picture is drawn at the card's size and scaled, so it comes from the image cache at
// once. Once landed it stays on the header cover until that has its own picture, so no
// placeholder flashes between them. Silk is painted at every size on the way.
//
// The layer clips to the panel, so a flight never passes over the rest of the window. A new
// navigation, or another flight, lands the current one at once. Skipped with reduced motion.
Item {
    id: layer

    // The header cover the copy flies to, or lies on.
    property Item target: null
    property rect start
    property real startRadius: 0
    // The copy that flies: a picture or silk.
    property Item copy: null
    property real progress: 0
    // What the silk copy is painted in.
    property silkLook silkLook

    readonly property int headerRadius: 12
    readonly property int smallestTarget: 8

    clip: true

    onProgressChanged: layer.place()

    function land() {
        takeOff.stop()
        flight.stop()
        handOver.stop()
        if (layer.copy !== null) {
            layer.copy.visible = false
            layer.copy.parent = layer
        }
        layer.copy = null
        layer.target = null
        App.coverFlight.landing = null
    }

    function canFlyTo(cover: Item): bool {
        return !Motion.reduced && cover !== null && cover.visible
    }

    function flyPicture(from: rect, source: url, artworkId: string, round: bool, cover: Item) {
        layer.land()
        if (!layer.canFlyTo(cover))
            return
        picture.source = source
        picture.artworkId = artworkId
        layer.begin(picture, from, round ? from.width / 2 : Theme.radiusXl, cover)
    }

    function flySilk(from: rect, look: silkLook, cover: Item) {
        layer.land()
        if (!layer.canFlyTo(cover))
            return
        layer.silkLook = look
        layer.begin(silk, from, Theme.radius2xl, cover)
    }

    // The copy lies on its card at once, and leaves as soon as the new page is laid out.
    function begin(copy: Item, from: rect, radius: real, cover: Item) {
        const start = layer.mapFromItem(null, from.x, from.y, from.width, from.height)
        if (!layer.shows(start))
            return
        layer.start = start
        layer.startRadius = radius
        layer.target = cover
        layer.copy = copy
        layer.progress = 0
        App.coverFlight.landing = cover
        layer.place()
        copy.opacity = 1
        copy.visible = true
        takeOff.triesLeft = takeOff.mostTries
        takeOff.restart()
    }

    function targetInView(): bool {
        const cover = layer.target
        return cover !== null && cover.visible && cover.width >= layer.smallestTarget
            && layer.shows(cover.mapToItem(layer, 0, 0, cover.width, cover.height))
    }

    function shows(area: rect): bool {
        return area.x + area.width > 0 && area.y + area.height > 0 && area.x < layer.width && area.y < layer.height
    }

    function between(from: real, to: real): real {
        return from + (to - from) * layer.progress
    }

    // Puts the copy where it is at this moment of the flight.
    function place() {
        if (layer.copy === null || layer.target === null)
            return
        const end = layer.progress > 0
            ? layer.target.mapToItem(layer, 0, 0, layer.target.width, layer.target.height) : layer.start
        const width = layer.between(layer.start.width, end.width)
        const endRadius = (layer.target as CollectionCover)?.radius ?? layer.headerRadius
        const radius = layer.between(layer.startRadius, endRadius)

        layer.copy.x = layer.between(layer.start.x, end.x)
        layer.copy.y = layer.between(layer.start.y, end.y)
        if (layer.copy === silk) {
            silk.width = width
            silk.height = layer.between(layer.start.height, end.height)
            silk.radius = radius
            return
        }
        picture.width = layer.start.width
        picture.height = layer.start.height
        picture.scale = width / layer.start.width
        picture.radius = radius / picture.scale
    }

    // The flight is over: the copy lies on the header cover, scrolling with it, until that
    // has its own picture.
    function settle() {
        const cover = layer.target as CollectionCover
        if (cover === null || cover.ready) {
            layer.land()
            return
        }
        App.coverFlight.landing = null
        layer.copy.parent = cover
        layer.copy.x = 0
        layer.copy.y = 0
    }

    ArtTile {
        id: picture

        visible: false
        transformOrigin: Item.TopLeft
    }

    SilkPicture {
        id: silk

        look: layer.silkLook
        visible: false
        // The words' dark foot goes, as the header has them beside the cover.
        foot: 1 - layer.progress
    }

    Timer {
        id: takeOff

        // A quarter of a second in all; a page that takes longer opens without a flight.
        readonly property int mostTries: 15
        property int triesLeft: 0

        interval: 16
        repeat: true
        onTriggered: {
            if (layer.targetInView()) {
                takeOff.stop()
                App.coverFlight.tookOff()
                flight.restart()
                return
            }
            takeOff.triesLeft -= 1
            if (takeOff.triesLeft <= 0)
                layer.land()
        }
    }

    NumberAnimation {
        id: flight

        target: layer
        property: "progress"
        from: 0
        to: 1
        duration: Motion.coverFlight
        easing: Motion.flight
        onFinished: layer.settle()
    }

    NumberAnimation {
        id: handOver

        target: layer.copy
        property: "opacity"
        to: 0
        duration: Motion.artCrossfade
        easing: Motion.standard
        onFinished: layer.land()
    }

    Connections {
        target: layer.target as CollectionCover

        function onReadyChanged() {
            if ((layer.target as CollectionCover).ready && !flight.running)
                handOver.restart()
        }
    }

    Connections {
        target: App.coverFlight

        function onFlightWanted(from, source, artworkId, round, target) {
            layer.flyPicture(from, source, artworkId, round, target)
        }

        function onSilkFlightWanted(from, look, target) {
            layer.flySilk(from, look, target)
        }
    }

    Connections {
        target: App.navigator

        // Not once the page has changed: by then the new one may have asked for its flight.
        function onLeaving() {
            layer.land()
        }
    }
}
