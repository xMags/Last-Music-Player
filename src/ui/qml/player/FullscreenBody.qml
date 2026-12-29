import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// The player column of the full-screen player: the large cover with its deep shadow, the
// title, artist and album line with the heart and share beside them, the seek row with its
// times below, and the controls. A radio station stands centred, with rings around its
// picture while it plays and its heart beside its name, and says that it is live where a
// song has the seek row. The owner sets the width and the cover size.
Item {
    id: body

    required property real artSize
    // The room around the column.
    readonly property int inset: 24
    // How far the rings go out, in covers.
    readonly property real wavesReach: 1.7

    // Moves keyboard focus to the play button (when the player opens).
    function focusPlay() {
        play.forceActiveFocus(Qt.OtherFocusReason)
    }

    implicitHeight: column.implicitHeight + 2 * inset

    ColumnLayout {
        id: column

        anchors.fill: parent
        anchors.margins: body.inset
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
            visible: App.playerBar.live
            text: App.playerBar.displayArtist
            font: Theme.fullscreenArtist
            lineHeight: Theme.lineHeightFullscreenArtist
            lineHeightMode: Text.FixedHeight
            color: Theme.fullscreenArtistText
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
        }

        RowLayout {
            Layout.fillWidth: true
            // The last button's glyph ends where the seek row does.
            Layout.rightMargin: -12
            visible: !App.playerBar.live
            spacing: 4

            ColumnLayout {
                Layout.fillWidth: true
                Layout.rightMargin: 8
                spacing: 4

                AppText {
                    Layout.fillWidth: true
                    text: App.playerBar.displayTitle
                    font: Theme.fullScreenTitle
                    lineHeight: Theme.lineHeightFullScreenTitle
                    lineHeightMode: Text.FixedHeight
                    color: Theme.fullscreenText
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }

                AppText {
                    Layout.fillWidth: true
                    text: App.playerBar.displayArtist
                    font: Theme.fullscreenArtist
                    color: Theme.fullscreenArtistText
                    elide: Text.ElideRight
                }

                AppText {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: Direction.parts(App.fullscreen.albumLine)
                    font: Theme.fullscreenMeta
                    color: Theme.fullscreenMetaText
                    elide: Text.ElideRight
                }
            }

            FullscreenHeart {
                visible: App.playerBar.likeable
            }

            FullscreenButton {
                Accessible.name: qsTr("Share this song")
                visible: App.share.available && App.playerBar.shareable
                iconName: "share"
                onClicked: App.playerBar.share()
            }
        }

        LiveLine {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: false
            Layout.maximumWidth: column.width
            Layout.topMargin: 18
            visible: App.playerBar.live
            onDark: true
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.topMargin: 14
            visible: !App.playerBar.live
            spacing: 6
            // Playback runs from left to right in every language.
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true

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

            Item {
                Layout.fillWidth: true
                implicitHeight: elapsed.implicitHeight

                AppText {
                    id: elapsed

                    anchors.left: parent.left
                    text: App.playerBar.elapsedText
                    font: Theme.fullscreenTime
                    color: Theme.fullscreenTimeText
                }

                AppText {
                    anchors.right: parent.right
                    text: App.playerBar.totalText
                    font: Theme.fullscreenTime
                    color: Theme.fullscreenTimeText
                }

                QualityBadge {
                    anchors.centerIn: parent
                    onDark: true
                    text: App.playerBar.quality
                    detail: App.playerBar.qualityDetail
                    onSettingsRequested: {
                        App.fullscreen.close()
                        App.navigator.openAudioQuality()
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.topMargin: 10
            implicitHeight: transport.implicitHeight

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
        }
    }
}
