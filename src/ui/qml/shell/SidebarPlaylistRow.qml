pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A playlist in the sidebar (.playlist-item, styles.css 346-367): a 32px
// swatch beside the name, 14px apart. Liked Songs has a white heart on the
// accent gradient; other playlists their cover mosaic (playlist-art.ts) with a
// 1px inset stroke, or a note when no song has a cover.
NavItem {
    id: row

    property bool liked: false
    // The "All playlists" row.
    property bool more: false
    // The cover (PlaylistCoverArt): "collage" or "image".
    property string coverStyle: "image"
    property url artworkUrl
    property var collage: []

    gap: 14
    leading: Item {
        implicitWidth: 32
        implicitHeight: 32

        // linear-gradient(135deg, accent-fill-2, accent-fill) for Liked Songs.
        DiagonalGradient {
            anchors.fill: parent
            visible: row.liked
            radius: Theme.radiusSm
            startColor: Theme.accentFill2
            endColor: Theme.accentFill
        }

        // Only a row on show fetches its covers: rows left out for height
        // would hold back the pictures that are on screen.
        Loader {
            anchors.fill: parent
            active: row.visible
            sourceComponent: CollectionCover {
                coverStyle: row.coverStyle
                source: row.artworkUrl
                collage: row.collage
                radius: Theme.radiusSm
                standIn: row.liked ? "image://placeholder/spots/white-heart"
                    : row.more ? "image://placeholder/spots/every-playlist" : "image://placeholder/objects/any-name"
            }
        }

        // box-shadow: inset 0 0 0 1px var(--stroke)
        Rectangle {
            anchors.fill: parent
            visible: !row.liked
            radius: Theme.radiusSm
            color: "transparent"
            border.width: 1
            border.color: Theme.stroke
        }
    }
}
