import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The middle of the full-screen player (.fs-body, styles.css 2121-2178): the
// large cover with its deep shadow, the title, artist and album line, the
// seek row, and the controls (like at the start, the transport in the
// middle, share at the end), in a centred column 6px apart inside 24px of
// padding. A radio station has rings around its picture while it plays, its heart
// beside its name, and says that it is live where a song has the seek row. The
// owner sets the width and the cover size.
Item {
    id: body

    required property real artSize
    // How far the rings go out, in covers.
    readonly property real wavesReach: 1.7

    // Moves keyboard focus to the play button (when the player opens).
    function focusPlay() {
        play.forceActiveFocus(Qt.OtherFocusReason)
    }

    implicitHeight: column.implicitHeight + 2 * 24

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: 24
        spacing: 6

        Item {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: body.artSize
            Layout.preferredHeight: body.artSize
            Layout.bottomMargin: 22

            RadioWaves {
                anchors.centerIn: parent
                width: body.artSize * body.wavesReach
                height: width
                color: Theme.fullscreenText
                running: App.playerBar.live && App.playerBar.playing
            }

            ArtTile {
                anchors.fill: parent
                radius: Theme.fullscreenArtRadius
                shadow: true
                shadowLayers: Theme.shadowFullscreenArt
                source: App.playerBar.artworkUrl
                artworkId: App.playerBar.artworkId
                successive: true
                onDark: true
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: false
            Layout.maximumWidth: column.width
            visible: App.playerBar.live
            spacing: 8

            // Keeps the name in the middle.
            Item {
                implicitWidth: stationHeart.implicitWidth
            }

            AppText {
                Layout.fillWidth: true
                text: App.playerBar.displayTitle
                font: Theme.fullScreenTitle
                color: Theme.fullscreenText
                elide: Text.ElideRight
            }

            FullscreenHeart {
                id: stationHeart
            }
        }

        AppText {
            Layout.fillWidth: true
            visible: !App.playerBar.live
            text: App.playerBar.displayTitle
            font: Theme.fullScreenTitle
            lineHeight: Theme.lineHeightFullScreenTitle
            lineHeightMode: Text.FixedHeight
            color: Theme.fullscreenText
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        }

        AppText {
            Layout.fillWidth: true
            text: App.playerBar.displayArtist
            font: Theme.fullscreenArtist
            lineHeight: Theme.lineHeightFullscreenArtist
            lineHeightMode: Text.FixedHeight
            color: Theme.fullscreenArtistText
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        }

        AppText {
            Layout.fillWidth: true
            Layout.topMargin: 4
            visible: text !== ""
            text: Direction.parts(App.fullscreen.albumLine)
            font: Theme.fullscreenMeta
            color: Theme.fullscreenMetaText
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        }

        LiveLine {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: false
            Layout.maximumWidth: column.width
            Layout.topMargin: 18
            visible: App.playerBar.live
            onDark: true
        }

        // .fs-seek: gap 12px, 18px below the text.
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 18
            visible: !App.playerBar.live
            spacing: 12
            // Playback runs from left to right in every language.
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

            AppText {
                id: elapsed

                text: App.playerBar.elapsedText
                font: Theme.fullscreenTime
                color: Theme.fullscreenTimeText
            }

            AppSlider {
                id: seek

                Layout.fillWidth: true
                // Nowhere to seek to until the length is known; it looks the same.
                enabled: App.playerBar.totalSeconds > 0
                opacity: 1
                fillColor: Theme.fullscreenSeekFill
                trackColor: Theme.fullscreenSeekTrack
                // The handle only for keyboard focus (styles.css 1501-1502)
                // and no time bubble (seek-bubble.ts is the bar's only).
                playerStyle: true
                trackThickness: 5
                engagedTrackThickness: 7
                Accessible.name: qsTr("Seek")
                waiting: App.playerBar.waiting
                valueText: App.playerBar.seekText
                sourceValue: App.playerBar.progress
                onMoved: App.playerBar.seekToRatio(seek.value)
            }

            AppText {
                // Keeps its place while the length is not known.
                Layout.minimumWidth: elapsed.implicitWidth
                text: App.playerBar.totalText
                font: Theme.fullscreenTime
                color: Theme.fullscreenTimeText
            }
        }

        // .fs-controls: 16px below the seek row.
        Item {
            Layout.fillWidth: true
            Layout.topMargin: 16
            implicitHeight: transport.implicitHeight

            FullscreenHeart {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                visible: !App.playerBar.live && App.playerBar.likeable
            }

            // .fs-transport: 16px apart.
            Row {
                id: transport

                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true
                anchors.centerIn: parent
                spacing: 16

                SpeedButton {
                    visible: App.playerBar.episode
                    anchors.verticalCenter: parent.verticalCenter
                    implicitWidth: 46
                    ink: Theme.fullscreenButtonGlyph
                    litInk: Theme.fullscreenText
                    litGround: Theme.fullscreenButtonHover
                }

                FullscreenButton {
                    visible: !App.playerBar.live && !App.playerBar.episode
                    Accessible.name: qsTr("Shuffle")
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "shuffle"
                    active: App.playerBar.shuffle
                    onClicked: App.playerBar.toggleShuffle()
                }

                FullscreenButton {
                    id: back

                    visible: App.playerBar.episode
                    Accessible.name: qsTr("Back %n second(s)", "", App.playerBar.backSeconds)
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "seconds-back"
                    iconSize: 32
                    skip: true
                    onClicked: App.playerBar.skipBack()

                    SkipSecondsText {
                        seconds: App.playerBar.backSeconds
                        iconSize: back.iconSize
                        font: Theme.fullscreenSkipSeconds
                        color: Theme.fullscreenText
                    }
                }

                FullscreenButton {
                    visible: !App.playerBar.episode
                    Accessible.name: qsTr("Previous")
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "skip-back"
                    iconSize: 26
                    skip: true
                    onClicked: App.playerBar.previous()
                }

                FullscreenPlayButton {
                    id: play

                    anchors.verticalCenter: parent.verticalCenter
                    playing: App.playerBar.playing
                    Accessible.name: App.playerBar.playing ? qsTr("Pause") : qsTr("Play")
                    onClicked: App.playerBar.togglePlay()
                }

                FullscreenButton {
                    id: ahead

                    visible: App.playerBar.episode
                    Accessible.name: qsTr("Ahead %n second(s)", "", App.playerBar.aheadSeconds)
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "seconds-ahead"
                    iconSize: 32
                    skip: true
                    onClicked: App.playerBar.skipAhead()

                    SkipSecondsText {
                        seconds: App.playerBar.aheadSeconds
                        iconSize: ahead.iconSize
                        font: Theme.fullscreenSkipSeconds
                        color: Theme.fullscreenText
                    }
                }

                FullscreenButton {
                    Accessible.name: App.playerBar.episode ? qsTr("Next episode") : qsTr("Next")
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "skip-fwd"
                    iconSize: App.playerBar.episode ? 20 : 26
                    skip: !App.playerBar.episode
                    onClicked: App.playerBar.next()
                }

                FullscreenButton {
                    visible: !App.playerBar.live && !App.playerBar.episode
                    Accessible.name: App.playerBar.repeatMode === 2 ? qsTr("Repeat one")
                        : App.playerBar.repeatMode === 1 ? qsTr("Repeat all") : qsTr("Repeat off")
                    anchors.verticalCenter: parent.verticalCenter
                    iconName: "repeat"
                    active: App.playerBar.repeatMode !== 0
                    badge: App.playerBar.repeatMode === 2 ? "1" : ""
                    onClicked: App.playerBar.cycleRepeat()
                }
            }

            FullscreenButton {
                Accessible.name: qsTr("Share this song")
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: App.share.available && App.playerBar.shareable
                iconName: "share"
                onClicked: App.playerBar.share()
            }
        }
    }
}
