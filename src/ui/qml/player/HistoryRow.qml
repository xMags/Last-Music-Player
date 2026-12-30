import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// A song played: its cover, its name over who it is by, and when it played. "..." takes the
// time's place while the row is pointed at.
SongButton {
    id: row

    required property url artworkUrl
    required property string artworkId
    required property string playedTime

    readonly property int coverSide: 44

    implicitHeight: coverSide + 2 * 6
    leftPadding: 8
    rightPadding: 8
    cornerRadius: Theme.radiusMd

    contentItem: RowLayout {
        opacity: row.contentOpacity
        spacing: 12

        ArtTile {
            Layout.preferredWidth: row.coverSide
            Layout.preferredHeight: row.coverSide
            radius: Theme.radiusMd
            source: row.artworkUrl
            artworkId: row.artworkId
        }

        Column {
            Layout.fillWidth: true
            Layout.minimumWidth: 0

            AppText {
                width: parent.width
                text: row.title
                font: Theme.trackTitle
                lineHeight: Theme.lineHeightTrackTitle
                lineHeightMode: Text.FixedHeight
                color: row.titleInk
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                text: row.unavailable ? row.unavailableReason : row.artist
                font: Theme.trackArtist
                lineHeight: Theme.lineHeightTrackArtist
                lineHeightMode: Text.FixedHeight
                color: row.unavailable ? Theme.danger : Theme.fgTertiary
                elide: Text.ElideRight
            }
        }

        Item {
            Layout.preferredWidth: Math.max(time.implicitWidth, more.width)
            Layout.fillHeight: true

            AppText {
                id: time

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: more.opacity === 0
                text: row.playedTime
                font: Theme.queueDuration
                color: Theme.fgTertiary
            }

            SongMore {
                id: more

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                song: row
            }
        }
    }
}
