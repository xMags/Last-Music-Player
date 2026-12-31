import QtQuick
import LastMusicPlayer

// One of the smaller cards beside the lead. Alone there it is as tall as the lead,
// with the cover over the words.
EpisodeButton {
    id: card

    property bool tall: false

    readonly property int coverSize: tall ? 130 : 99

    padding: 14
    implicitHeight: 127

    HoverRise {
        id: rise

        lifted: card.hovered
    }

    background: CoverGround {
        id: ground

        transform: rise
        cover: card.artworkUrl
        glowCentre: Qt.point(Direction.place(0.2 * width, 0, width), 0.4 * height)
        glowRadius: Qt.size(300, 220)

        FocusRing {
            shown: card.visualFocus
            controlRadius: ground.radius
        }
    }

    contentItem: Item {
        id: content

        transform: rise

        EpisodeCover {
            id: cover

            anchors.left: parent.left
            width: card.coverSize
            height: card.coverSize
            radius: Theme.radiusLg
            source: card.artworkUrl
            artworkId: card.artworkId
            pointedAt: card.pointedAt
            current: card.current
            playing: card.playing
        }

        Column {
            id: words

            readonly property real startX: card.tall ? 0 : cover.width + 16

            x: Direction.place(startX, width, content.width)
            y: card.tall ? cover.height + 16 : 0
            width: content.width - startX

            AppText {
                width: parent.width
                text: card.title
                font: Theme.sideTitle
                lineHeight: Theme.lineHeightSideTitle
                lineHeightMode: Text.FixedHeight
                color: ground.ink
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
            }

            AppText {
                width: parent.width
                text: card.timeText
                font: Theme.episodeFact
                lineHeight: Theme.lineHeightEpisodeFact
                lineHeightMode: Text.FixedHeight
                color: ground.quietInk
                elide: Text.ElideRight
            }
        }

        EpisodeProgress {
            x: words.x
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 4
            width: words.width
            visible: card.started
            progress: card.progress
            ink: ground.ink
        }
    }
}
