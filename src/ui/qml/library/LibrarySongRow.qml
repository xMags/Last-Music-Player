pragma ComponentBehavior: Bound

import QtQuick
import LastMusicPlayer

// One song of the Songs table, in the columns the table lays out.
SongButton {
    id: row

    required property int index
    required property string album
    required property string genre
    required property string playCount
    required property SongColumns columns

    implicitHeight: 42
    restColor: index % 2 === 1 ? Theme.surfaceAlt : "transparent"

    component Cell: AppText {
        height: row.height
        leftPadding: row.columns.cellPadding
        rightPadding: row.columns.cellPadding
        verticalAlignment: Text.AlignVCenter
        font: Theme.collectionInfo
        color: Theme.fgSecondary
        elide: Text.ElideRight
    }

    contentItem: Row {
        opacity: row.contentOpacity
        leftPadding: Direction.mirrored ? 0 : row.columns.edgePadding
        rightPadding: Direction.mirrored ? row.columns.edgePadding : 0

        TrackNumberCell {
            width: row.columns.number
            height: row.height
            number: row.number
            hovered: row.hovered
            playing: row.playing
            unavailable: row.unavailable
        }

        Item {
            width: row.columns.title
            height: row.height

            AppText {
                anchors.left: parent.left
                anchors.leftMargin: row.columns.cellPadding
                anchors.right: more.left
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                text: row.title
                font: Theme.trackTitle
                color: row.titleInk
                elide: Text.ElideRight
            }

            SongMore {
                id: more

                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                song: row
            }
        }

        Cell {
            width: row.columns.time
            horizontalAlignment: Text.AlignRight
            text: row.unavailable ? "-" : row.durationText
        }

        Cell {
            width: row.columns.artist
            text: row.unavailable ? row.unavailableReason : row.artist
            color: row.unavailable ? Theme.danger : Theme.fgSecondary
        }

        Cell {
            width: row.columns.album
            text: row.album
        }

        Cell {
            width: row.columns.genre
            visible: row.columns.wide
            text: row.genre
        }

        Item {
            width: row.columns.heart
            height: row.height

            SongHeart {
                anchors.centerIn: parent
                song: row
            }
        }

        Cell {
            width: row.columns.plays
            visible: row.columns.wide
            horizontalAlignment: Text.AlignRight
            text: row.playCount
        }
    }
}
