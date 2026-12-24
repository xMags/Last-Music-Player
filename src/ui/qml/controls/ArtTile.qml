pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A cover: the picture at `source` with rounded corners. While the picture is
// on its way, or its owner is still loading what it belongs to (`pending`), a
// plain skeleton block holds its place; a drawing chosen from `artworkId` (a
// cover design, or a person on a round tile) shows only when there is no
// picture or it cannot load.
//
// When `source` changes to another picture, the old one stays until the new
// one has loaded and fades in over it (a song's cover giving way to the
// next). When it changes to none, as an owner clears it while it loads
// something else, the old picture goes at once: it never stands in for
// another thing.
Item {
    id: root

    property url source
    // Picks the placeholder drawing; the same id always gets the same one.
    property string artworkId
    // Only the gradient when there is no picture, no drawing: for tiles that
    // are a colour wash or sit inside a drawn cover.
    property bool bare: false
    property real radius: Theme.radiusMd
    property bool shadow: false
    property var shadowLayers: Theme.shadowArt
    // The owner is still loading the thing this picture belongs to, so an
    // empty `source` means "not known yet", not "none".
    property bool pending: false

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
    // Pictures are decoded at the tile's size in pixels. A zero size means
    // "full resolution" to an image, so the size is only known while the tile
    // is laid out and in a window (Screen.devicePixelRatio is 0 outside one):
    // nothing loads before that, and the last size is kept after it, so a
    // tile being torn down does not load its picture again at full size.
    readonly property bool sized: root.width > 0 && root.height > 0 && Screen.devicePixelRatio > 0
    property size decodeSize

    Binding on decodeSize {
        when: root.sized
        value: Qt.size(Math.ceil(root.width * Screen.devicePixelRatio), Math.ceil(root.height * Screen.devicePixelRatio))
        restoreMode: Binding.RestoreNone
    }

    implicitWidth: 160
    implicitHeight: 160

    onSourceChanged: root.load()
    onDecodeSizeChanged: root.load()

    // The only place the images get a source or a size, always the size
    // first: a bound size can lag behind the source and load the picture at
    // the old size (or at full size) before the right one.
    function load() {
        const size = root.decodeSize
        if (size.width <= 0 || size.height <= 0)
            return
        if (current.source.toString() === root.source.toString() && current.sourceSize.width === size.width
                && current.sourceSize.height === size.height)
            return
        previous.source = ""
        fadeIn.stop()
        // Kept only to fade into a new picture; with none coming it goes now.
        if (current.status === Image.Ready && root.source.toString() !== "") {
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
        if (Motion.reduced || previous.source.toString() === "") {
            current.opacity = 1
            previous.source = ""
            return
        }
        fadeIn.restart()
    }

    BoxShadow {
        anchors.fill: parent
        visible: root.shadow
        layers: root.shadowLayers
        radius: root.radius
    }

    // The picture is on its way: one tinted block, no layer or effect, so a
    // shelf of loading covers costs next to nothing to build, with the line
    // glyph (a person on a round tile) made only while it shows. No sweep of
    // its own: bands belong to groups. Hidden once the picture or its
    // placeholder covers it, so it cannot show through their soft edge.
    Rectangle {
        id: skeleton

        objectName: "coverSkeleton"
        anchors.fill: parent
        visible: !root.placeholderReady && !root.covered
        radius: root.radius
        color: Theme.skeleton

        // Built in the frames after the block appears, not in the turn that
        // made it: a page often starts loading many covers at once. Let go
        // when the tile goes, so a build still under way ends while the
        // tile's context is alive (see Skeleton).
        Loader {
            id: glyphLoader

            anchors.centerIn: parent
            asynchronous: true
            active: skeleton.visible && Math.min(root.width, root.height) >= 32
            sourceComponent: SkeletonGlyph {
                side: Math.min(root.width, root.height)
                person: root.round
            }
        }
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
            person: root.round
            plain: root.bare
            radius: root.radius
            pixelSide: Math.max(root.decodeSize.width, root.decodeSize.height)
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

    // A slow picture should not keep the old one up for long.
    Timer {
        id: revealTimeout

        interval: Motion.artRevealTimeout
        onTriggered: previous.source = ""
    }

    Component.onCompleted: root.load()
    Component.onDestruction: glyphLoader.active = false
}
