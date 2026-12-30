pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// A song as one line: its cover (or its number, under an album), its name, who it is by,
// the heart, its length and "...", over a hairline.
SongButton {
    id: line

    required property url artworkUrl
    required property string artworkId

    // The lower line of an album's songs, with the number in the cover's place.
    property bool numbered: false
    // Says which songs are downloaded; needless in a list of downloads.
    property bool marksDownloads: true
    readonly property int coverSide: 42

    implicitHeight: numbered ? 42 : 58

    contentItem: RowLayout {
        opacity: line.contentOpacity
        spacing: line.numbered ? 8 : 14

        TrackNumberCell {
            Layout.preferredWidth: 24
            Layout.fillHeight: true
            visible: line.numbered
            number: line.number
            hovered: line.hovered
            playing: line.playing
            unavailable: line.unavailable
        }

        ArtTile {
            Layout.preferredWidth: line.coverSide
            Layout.preferredHeight: line.coverSide
            visible: !line.numbered
            radius: 6
            source: line.artworkUrl
            artworkId: line.artworkId
        }

        Item {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 130
            Layout.fillHeight: true

            Row {
                id: name

                readonly property real markSpace: mark.visible ? mark.width + spacing : 0

                anchors.verticalCenter: parent.verticalCenter
                spacing: 6

                AppText {
                    width: Math.min(Math.ceil(implicitWidth), name.parent.width - name.markSpace)
                    text: line.title
                    font: Theme.trackTitle
                    color: line.titleInk
                    elide: Text.ElideRight
                }

                DownloadMark {
                    id: mark

                    anchors.verticalCenter: parent.verticalCenter
                    remoteUrl: line.marksDownloads ? line.remoteUrl : ""
                }
            }
        }

        AppText {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 100
            visible: !line.numbered || line.unavailable
            text: line.unavailable ? line.unavailableReason : line.artist
            font: Theme.collectionInfo
            color: line.unavailable ? Theme.danger : Theme.fgSecondary
            elide: Text.ElideRight
        }

        SongHeart { song: line }

        AppText {
            Layout.preferredWidth: 48
            horizontalAlignment: Text.AlignRight
            text: line.unavailable ? "-" : line.durationText
            font: Theme.trackNumber
            color: Theme.fgTertiary
        }

        SongMore { song: line }
    }

    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: 1
        color: Theme.divider
    }
}
