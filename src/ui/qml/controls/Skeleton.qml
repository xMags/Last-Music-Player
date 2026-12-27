pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One loading placeholder block: the accent tinted into the surface, no
// border. Title lines use the stronger tint. A block for a `cover` or an
// `artist` carries the loading picture. Groups of blocks share one sweep
// (SkeletonRows, SkeletonGrid, ShelfSkeleton); a block used on its own sets
// `sweep`.
Rectangle {
    id: block

    property bool sweep: false
    property bool strong: false
    property bool cover: false
    property bool artist: false

    radius: Theme.radiusMd
    color: block.strong ? Theme.skeletonStrong : Theme.skeleton

    Loader {
        anchors.fill: parent
        active: (block.cover || block.artist) && block.width > 0 && Screen.devicePixelRatio > 0
        sourceComponent: LoadingPicture {
            person: block.artist
            radius: block.radius
            pixelSide: Math.ceil(block.width * Screen.devicePixelRatio)
        }
    }

    // Made only for a block that sweeps on its own: most share a group's.
    Loader {
        anchors.fill: parent
        active: block.sweep
        sourceComponent: SkeletonSweep {}
    }
}
