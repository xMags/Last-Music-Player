import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The playing song above the queue in the side panel, as one more row of it.
ColumnLayout {
    spacing: 8

    PanelHeading {
        Layout.fillWidth: true
        Layout.topMargin: 10
        text: qsTr("Now playing")
    }

    Item {
        Layout.fillWidth: true
        Layout.topMargin: 6
        implicitHeight: song.implicitHeight

        RowLayout {
            id: song

            anchors.fill: parent
            spacing: 12

            ArtTile {
                Layout.preferredWidth: 44
                Layout.preferredHeight: 44
                radius: Theme.radiusMd
                source: App.playerBar.artworkUrl
                artworkId: App.playerBar.artworkId
                successive: true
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
        }

        PlayingSongMenu {}
    }
}
