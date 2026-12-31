pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A cover: the picture at `source` with rounded corners. While the picture is
// on its way, or its owner is still loading what it belongs to (`pending`), a
// skeleton block holds its place, soon with a loading picture on it; a drawing
// chosen from `artworkId` (a cover design, or an artist on a round tile) or
// `standIn` shows only when there is no picture or it cannot load.
//
// When `source` changes to another picture of the same thing (`artworkId`), the
// old one stays until the new one has loaded and fades in over it. A tile that
// is given another thing (a list hands its tiles on to other rows) drops the
// old picture at once: it never stands under another name. Only a
// `successive` tile keeps it then too.
Item {
    id: root

    property url source
    // Picks the placeholder drawing; the same id always gets the same one.
    property string artworkId
    // Shown when there is no picture, instead of the drawing for `artworkId`.
    property url standIn
    // Only the gradient when there is no picture, no drawing: for tiles that
    // are a colour wash or sit inside a drawn cover.
    property bool bare: false
    // It is an artist's picture: on its way, or missing, a portrait holds its place.
    property bool person: round
    property real radius: Theme.radiusMd
    property bool shadow: false
    property var shadowLayers: Theme.shadowArt
    // The owner is still loading the thing this picture belongs to, so an
    // empty `source` means "not known yet", not "none".
    property bool pending: false
    // The place of one thing after another, such as the playing song: each
    // cover gives way to the next.
    property bool successive: false
    // Loading in the full-screen player's colours.
    property bool onDark: false

    // While the tile is being made its size and source arrive one by one;
    // each would start a load of its own.
    property bool made: false
    // The loading picture is up (LoadingArt says when).
    property bool loadingArtShown: false
    // Whose picture the tile shows, or is loading.
    property string shownArtworkId
    readonly property bool loaded: current.status === Image.Ready
    // No picture to wait for: none was given (and none is still to come), or
    // it could not load.
    readonly property bool pictureMissing: (root.source.toString() === "" && !root.pending)
        || current.status === Image.Error
    // The picture fully drawn over everything under it.
    readonly property bool covered: root.loaded && current.opacity >= 1
    // The drawing that stands in for a missing picture has loaded.
    readonly property bool placeholderReady: (missing.item as ArtPlaceholder)?.ready ?? false
    readonly property bool round: root.radius >= Math.min(root.width, root.height) / 2 - 0.5
    // Pictures are decoded at the tile's size. A zero size means "full
    // resolution" to an image, so the size is only known while the tile is
    // laid out and in a window (Screen.devicePixelRatio is 0 outside one):
    // nothing loads before that, and the last size is kept after it, so a
    // tile being torn down does not load its picture again at full size.
    readonly property bool sized: root.width > 0 && root.height > 0 && Screen.devicePixelRatio > 0
    property size decodeSize
    readonly property real screenScale: Screen.devicePixelRatio

    Binding on decodeSize {
        when: root.sized
        value: Qt.size(Math.ceil(root.width), Math.ceil(root.height))
        restoreMode: Binding.RestoreNone
    }

    implicitWidth: 160
    implicitHeight: 160

    onSourceChanged: root.load()
    onDecodeSizeChanged: root.followSize()
    onScreenScaleChanged: root.load()
    // The id may change before the source or after it, in the same turn.
    onArtworkIdChanged: {
        if (!root.canCrossfade())
            root.dropPrevious()
        Qt.callLater(root.noteOwner)
    }

    function canCrossfade(): bool {
        return root.successive || root.shownArtworkId === root.artworkId
    }

    // Once the turn that changed the source, the id or both is over.
    function noteOwner() {
        root.shownArtworkId = root.artworkId
    }

    function dropPrevious() {
        previous.source = ""
        if (fadeIn.running) {
            fadeIn.stop()
            current.opacity = 1
        }
    }

    // The block has just come up or gone.
    function holdPlace() {
        root.loadingArtShown = false
        if (skeleton.visible)
            Qt.callLater(root.takeOver)
    }

    // Once the turn is over in which the placeholders made way.
    function takeOver() {
        if (skeleton.visible && LoadingArt.takesOver())
            root.loadingArtShown = true
    }

    // An image provider is asked at the screen's own scale already, a file is not.
    function sizeToAskFor(): size {
        const scale = root.source.toString().startsWith("file:") ? root.screenScale : 1
        return Qt.size(Math.ceil(root.decodeSize.width * scale), Math.ceil(root.decodeSize.height * scale))
    }

    // While a window or a panel is being resized the picture in hand is drawn at
    // the size of the moment; it is decoded again once the size has settled.
    function followSize() {
        const size = root.sizeToAskFor()
        const nearlyRight = current.source.toString() === root.source.toString()
            && size.width <= current.sourceSize.width * 1.5 && size.height <= current.sourceSize.height * 1.5
        if (nearlyRight)
            sizeSettled.restart()
        else
            root.load()
    }

    // The only place the images get a source or a size, always the size
    // first: a bound size can lag behind the source and load the picture at
    // the old size (or at full size) before the right one.
    function load() {
        if (!root.made)
            return
        const size = root.sizeToAskFor()
        if (size.width <= 0 || size.height <= 0)
            return
        if (current.source.toString() === root.source.toString() && current.sourceSize.width === size.width
                && current.sourceSize.height === size.height)
            return
        previous.source = ""
        fadeIn.stop()
        Qt.callLater(root.noteOwner)
        // Kept only to fade into a new picture; with none coming it goes now.
        if (current.status === Image.Ready && root.source.toString() !== "" && root.canCrossfade()) {
            previous.sourceSize = current.sourceSize
            previous.source = current.source
        }
        current.opacity = 0
        current.source = ""
        current.sourceSize = size
        current.source = root.source
        revealTimeout.restart()
    }

    function reveal() {
        revealTimeout.stop()
        // The same picture at another size takes over unseen.
        const samePicture = previous.source.toString() === current.source.toString()
        if (Motion.reduced || previous.source.toString() === "" || samePicture) {
            current.opacity = 1
            previous.source = ""
            return
        }
        fadeIn.restart()
    }

    BoxShadow {
        anchors.fill: parent
        // A block of glass has none: it would show through.
        visible: root.shadow && !(root.onDark && skeleton.visible)
        layers: root.shadowLayers
        radius: root.radius
    }

    // The picture is on its way: one tinted block, no layer or effect, so a
    // shelf of loading covers costs next to nothing to build. No sweep of its
    // own: bands belong to groups. Hidden once the picture or its placeholder
    // covers it, so it cannot show through their soft edge.
    Rectangle {
        id: skeleton

        objectName: "coverSkeleton"
        anchors.fill: parent
        visible: !root.placeholderReady && !root.covered
        radius: root.radius
        color: root.onDark ? Theme.fullscreenSkeleton : Theme.skeleton

        onVisibleChanged: root.holdPlace()

        Loader {
            objectName: "coverLoadingPicture"
            anchors.fill: parent
            active: skeleton.visible && root.loadingArtShown && root.decodeSize.width > 0
            sourceComponent: LoadingPicture {
                person: root.person
                onDark: root.onDark
                radius: root.radius
                longerSide: Math.max(root.decodeSize.width, root.decodeSize.height)
            }
        }
    }

    Timer {
        interval: Motion.loadingArtDelay
        running: skeleton.visible && !root.loadingArtShown
        onTriggered: root.loadingArtShown = true
    }

    // Made only for a cover with no picture, and let go as soon as one is on
    // its way.
    Loader {
        id: missing

        objectName: "coverMissingTile"
        anchors.fill: parent
        active: root.pictureMissing && root.decodeSize.width > 0
        sourceComponent: ArtPlaceholder {
            artworkId: root.artworkId
            standIn: root.standIn
            person: root.person
            plain: root.bare
            radius: root.radius
            longerSide: Math.max(root.decodeSize.width, root.decodeSize.height)
        }
    }

    // The pictures load here but are drawn by CoverPicture, straight from
    // their textures: inside the masked layer they were resampled twice when
    // the tile did not sit on whole pixels, which blurred them.
    Image {
        id: previous

        objectName: "previousPicture"
        anchors.fill: parent
        asynchronous: true
        visible: false
    }

    Image {
        id: current

        objectName: "currentPicture"
        anchors.fill: parent
        asynchronous: true
        visible: false
        opacity: 0

        onStatusChanged: {
            if (status === Image.Ready)
                root.reveal()
            else if (status === Image.Error)
                previous.source = ""
        }
    }

    // The old picture is drawn only while the new one fades in over it.
    Loader {
        anchors.fill: parent
        active: previous.source.toString() !== ""

        sourceComponent: CoverPicture {
            picture: previous
            radius: root.radius
        }
    }

    CoverPicture {
        anchors.fill: parent
        picture: current
        radius: root.radius
    }

    NumberAnimation {
        id: fadeIn

        target: current
        property: "opacity"
        to: 1
        duration: Motion.artCrossfade
        easing: Motion.standard
        onFinished: previous.source = ""
    }

    Timer {
        id: sizeSettled

        interval: 150
        onTriggered: root.load()
    }

    // A slow picture should not keep the old one up for long.
    Timer {
        id: revealTimeout

        interval: Motion.artRevealTimeout
        onTriggered: previous.source = ""
    }

    Component.onCompleted: {
        root.holdPlace()
        root.made = true
        root.load()
    }
}
