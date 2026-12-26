import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// One song row while its song is on the way: the blocks stand where TrackRow
// puts the number, the cover, the title and artist, the album, the length and
// the heart, at the same height, so nothing moves when the song comes.
Item {
    id: row

    property bool compact: false

    readonly property int artSize: row.compact ? 28 : 36
    readonly property bool albumShown: row.width >= 560
    readonly property int sidePadding: 20
    readonly property int columnGap: 16

    implicitWidth: 600
    implicitHeight: row.compact ? row.artSize + 2 * 6 + 1
                                : Math.max(row.artSize, Theme.lineHeightTrackTitle + Theme.lineHeightTrackArtist) + 2 * 8 + 1

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: row.sidePadding
        anchors.rightMargin: row.sidePadding
        spacing: row.columnGap

        Item {
            Layout.preferredWidth: 40
            Layout.fillHeight: true

            Skeleton {
                anchors.centerIn: parent
                width: 12
                height: 8
                radius: 4
            }
        }

        Skeleton {
            Layout.preferredWidth: row.artSize
            Layout.preferredHeight: row.artSize
            radius: 6
            glyph: "note"
        }

        Item {
            id: lines

            // 12px after the cover, as TrackRow's text.
            Layout.leftMargin: 12 - row.columnGap
            Layout.fillWidth: true
            Layout.preferredHeight: 11 + 7 + 9

            Skeleton {
                anchors.left: parent.left
                width: Math.min(260, lines.width * 0.72)
                height: 11
                radius: 5.5
                strong: true
            }

            Skeleton {
                anchors.left: parent.left
                y: 18
                width: Math.min(170, lines.width * 0.48)
                height: 9
                radius: 4.5
            }
        }

        Item {
            Layout.preferredWidth: 200
            Layout.fillHeight: true
            visible: row.albumShown

            Skeleton {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 148
                height: 10
                radius: 5
            }
        }

        Item {
            Layout.preferredWidth: 60
            Layout.fillHeight: true

            Skeleton {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 34
                height: 9
                radius: 4.5
            }
        }

        // The heart, at the start of its 40px column.
        Item {
            Layout.preferredWidth: 40
            Layout.fillHeight: true

            Skeleton {
                anchors.left: parent.left
                anchors.leftMargin: 6
                anchors.verticalCenter: parent.verticalCenter
                width: 16
                height: 16
                radius: 8
            }
        }
    }
}
