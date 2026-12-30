pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// A playlist in the sidebar (.playlist-item, styles.css 346-367): a 26px
// swatch (32px without labels) beside the name. Liked Songs has a white heart on the
// accent gradient; other playlists their cover mosaic (playlist-art.ts) with a
// 1px inset stroke, or a note when no song has a cover.
NavItem {
    id: row

    property bool liked: false
    // The cover (PlaylistCoverArt): "collage" or "image".
    property string coverStyle: "image"
    property url artworkUrl
    property var collage: []

    hasMenu: true
    gap: collapsed ? 14 : 10
    leading: Item {
        implicitWidth: row.collapsed ? 32 : 26
        implicitHeight: implicitWidth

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
                standIn: row.liked ? "image://placeholder/spots/white-heart" : "image://placeholder/objects/any-name"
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
