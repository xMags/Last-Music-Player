pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// An episode to go on with, on the Podcasts page: its cover, which fades into a ground in
// the cover's colour, then the podcast, the title and how much is left. It plays or pauses
// wherever it is pressed; the podcast's name opens the podcast.
EpisodeButton {
    id: card

    readonly property int inset: 16
    // How far the words reach up over the faded foot of the cover.
    readonly property int overlap: 14
    readonly property HoverRise rise: HoverRise { lifted: card.hovered }

    signal podcastRequested()

    implicitHeight: width - overlap + words.implicitHeight + inset

    HoverHandler {
        id: pointer
    }

    contentItem: Item {
        CardFrame {
            id: frame

            anchors.fill: parent
            hovered: card.hovered
            rise: card.rise
            pointerAt: pointer.point.position
            radius: 16
            overflows: true

            CoverGround {
                id: ground

                anchors.fill: parent
                cover: card.artworkUrl
                glowCentre: Qt.point(width / 2, 0.8 * width)
                glowRadius: Qt.size(1.1 * width, 0.9 * width)
            }

            ArtTile {
                id: cover

                width: parent.width
                height: width
                radius: 0
                source: card.artworkUrl
                artworkId: card.artworkId

                layer.enabled: true
                layer.smooth: true
                layer.effect: ShaderEffect {
                    fragmentShader: "qrc:/qt/qml/LastMusicPlayer/shaders/cardcover.frag.qsb"
                }
            }
        }

        Rectangle {
            anchors.fill: frame
            transform: card.rise
            visible: Theme.highContrast
            radius: frame.radius
            color: "transparent"
            border.width: 1
            border.color: Theme.stroke
        }

        FocusRing {
            transform: card.rise
            shown: card.visualFocus
            controlRadius: frame.radius
        }

        Column {
            id: words

            transform: card.rise
            x: card.inset
            y: card.width - card.overlap
            width: card.width - 2 * card.inset

            LinkButton {
                id: podcastLink

                anchors.left: parent.left
                width: Math.min(implicitWidth, parent.width)
                text: card.podcast
                labelFont: Theme.episodeText
                labelColor: podcastLink.hovered ? ground.ink : ground.quietInk
                focusColor: ground.ink
                onClicked: card.podcastRequested()
            }

            AppText {
                width: parent.width
                topPadding: 2
                // Two lines also for a short title, so the cards of a row are equally high.
                height: topPadding + 2 * lineHeight
                text: card.title
                font: Theme.leadTitle
                lineHeight: Theme.lineHeightLeadTitle
                lineHeightMode: Text.FixedHeight
                color: ground.ink
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
            }

            RowLayout {
                width: parent.width
                height: 32
                spacing: 10

                Item {
                    implicitWidth: 16
                    implicitHeight: 16

                    Icon {
                        anchors.centerIn: parent
                        visible: !card.current
                        name: "play"
                        size: 16
                        color: ground.ink
                    }

                    EqBars {
                        anchors.centerIn: parent
                        visible: card.current
                        running: card.playing
                        color: ground.ink
                    }
                }

                EpisodeProgress {
                    Layout.fillWidth: true
                    visible: card.started
                    progress: card.progress
                    ink: ground.ink
                }

                AppText {
                    Layout.fillWidth: !card.started
                    text: card.timeText
                    font: Theme.episodeText
                    color: ground.quietInk
                    elide: Text.ElideRight
                }

                DownloadMark {
                    remoteUrl: card.remoteUrl
                }
            }
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: card.contentItem
    }
}
