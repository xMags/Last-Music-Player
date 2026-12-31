pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The playing song or station above the rest of the side panel, as one more row of it or,
// when the user asks for it in Settings, with a cover as wide as the panel.
ColumnLayout {
    property alias heading: label.text

    spacing: 8

    PanelHeading {
        id: label

        Layout.fillWidth: true
        Layout.topMargin: 10
        text: qsTr("Now playing")
    }

    Item {
        Layout.fillWidth: true
        Layout.topMargin: 6
        implicitHeight: song.implicitHeight

        Loader {
            id: song

            width: parent.width
            sourceComponent: App.settings.largeQueueCover ? large : small
        }

        PlayingSongMenu {}
    }

    Component {
        id: large

        QueueNowPlayingHeader {}
    }

    Component {
        id: small

        RowLayout {
            spacing: 12

            ArtTile {
                Layout.preferredWidth: 44
                Layout.preferredHeight: 44
                radius: Theme.radiusMd
                source: App.playerBar.artworkUrl
                artworkId: App.playerBar.artworkId
                successive: true

                // For a station's white logo on a white panel.
                Rectangle {
                    anchors.fill: parent
                    visible: App.playerBar.live
                    radius: Theme.radiusMd
                    color: "transparent"
                    border.width: 1
                    border.color: Theme.stroke
                }
            }

            Column {
                Layout.fillWidth: true
                Layout.minimumWidth: 0

                AppText {
                    width: parent.width
                    text: App.playerBar.title
                    font: Theme.trackTitle
                    lineHeight: Theme.lineHeightTrackTitle
                    lineHeightMode: Text.FixedHeight
                    color: Theme.accentColor
                    elide: Text.ElideRight
                }

                AppText {
                    width: parent.width
                    text: App.playerBar.artist
                    font: Theme.trackArtist
                    lineHeight: Theme.lineHeightTrackArtist
                    lineHeightMode: Text.FixedHeight
                    color: Theme.fgTertiary
                    elide: Text.ElideRight
                }
            }

            StationHeart {}
        }
    }
}
