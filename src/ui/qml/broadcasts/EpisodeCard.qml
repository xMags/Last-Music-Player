import QtQuick
import LastMusicPlayer

// A new episode in a list of several podcasts: the cover, the title, and its podcast
// with its day and how much is left of it.
EpisodeButton {
    id: card

    required property string dateText

    // How far the lit row reaches beyond the cover and the words, which stay in line
    // with the page.
    readonly property int reach: 10
    readonly property int coverSize: 56

    implicitHeight: Math.max(coverSize, words.implicitHeight) + 2 * 10 + 1

    background: Item {
        EpisodeRowBackground {
            anchors.fill: parent
            anchors.leftMargin: -card.reach
            anchors.rightMargin: -card.reach
            episode: card
            radius: 12
        }

        Rectangle {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            // Under the words only.
            width: parent.width - card.coverSize - 16
            height: 1
            color: Theme.stroke
        }
    }

    contentItem: Item {
        EpisodeCover {
            id: cover

            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: card.coverSize
            height: card.coverSize
            radius: 10
            source: card.artworkUrl
            artworkId: card.artworkId
            pointedAt: card.pointedAt
            current: card.current
            playing: card.playing
        }

        Column {
            id: words

            anchors.left: cover.right
            anchors.leftMargin: 16
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter

            EpisodeTitle {
                width: parent.width
                text: card.title
                remoteUrl: card.remoteUrl
                current: card.current
                played: card.played
            }

            AppText {
                width: parent.width
                topPadding: 2
                text: Direction.parts([card.podcast, card.dateText, card.timeText].filter(part => part !== "").join(" · "))
                font: Theme.episodeText
                lineHeight: Theme.lineHeightEpisodeText
                lineHeightMode: Text.FixedHeight
                color: Theme.fgSecondary
                elide: Text.ElideRight
            }

            Item {
                width: 1
                height: 5
                visible: card.started
            }

            EpisodeProgress {
                anchors.left: parent.left
                visible: card.started
                progress: card.progress
            }
        }
    }
}
