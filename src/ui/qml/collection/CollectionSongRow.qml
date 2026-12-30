pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import LastMusicPlayer

// A song on a page with a picture (PictureGround), lying on the page itself: its cover, its
// name over its artist and its album, or its number and its name under an album, over a
// hairline that starts where the words do. The heart and "..." come while it is pointed at.
SongButton {
    id: row

    required property url artworkUrl
    required property string artworkId
    required property string album
    required property pageLook look

    // Under an album: the number in the cover's place, and the artist only where it is
    // not `albumArtist`.
    property bool numbered: false
    property string albumArtist: ""
    property bool compact: false
    property bool selected: false
    // Under the name; empty for a name alone.
    property string secondLine: numbered || compact ? "" : artist
    property bool showsColumn: width >= 560
    // Which of Ctrl and Shift were held when the click began.
    property int pressModifiers: Qt.NoModifier

    readonly property int coverSide: compact ? 32 : 42
    // How far the row's tint reaches past its content.
    readonly property int tintReach: 8
    readonly property bool pointedAt: hovered || visualFocus || more.activeFocus || heart.activeFocus
    readonly property string columnText: {
        if (numbered)
            return artist !== albumArtist ? artist : ""
        return compact ? artist : album
    }

    implicitHeight: compact ? 42 : numbered ? 48 : 58

    // Sees the press before the button does, only to note the modifiers.
    TapHandler {
        id: leftPress

        acceptedButtons: Qt.LeftButton
        gesturePolicy: TapHandler.DragThreshold
        onPressedChanged: {
            if (pressed)
                row.pressModifiers = leftPress.point.modifiers
        }
    }

    // A song that starts while its row is there: a band of light crosses it. The band is
    // made for the first time it is needed.
    onPlayingChanged: {
        if (!row.playing || Motion.reduced || !row.visible)
            return
        band.active = true
        const sweep = band.item as RowSweep
        if (sweep !== null)
            sweep.play()
    }

    background: Rectangle {
        x: -row.tintReach
        width: row.width + 2 * row.tintReach
        radius: 8
        clip: true
        color: row.selected ? Theme.accentSoft2
             : row.playing ? Theme.accentSel
             : row.hovered && !row.unavailable ? row.look.rowHover : "transparent"

        PressRipple {
            enabled: !row.unavailable
            radius: 8
        }

        Loader {
            id: band

            anchors.fill: parent
            active: false
            sourceComponent: RowSweep {}
        }

        Rectangle {
            readonly property real start: row.tintReach + content.wordsStart

            x: Direction.place(start, width, parent.width)
            anchors.bottom: parent.bottom
            width: parent.width - start - row.tintReach
            // One pixel of the screen, or scaled screens draw some lines thicker than others.
            height: 1 / Math.max(1, Screen.devicePixelRatio)
            color: row.look.line
        }

        FocusRing {
            shown: row.visualFocus
            controlRadius: 8
            offset: -2 - Theme.focusRingWidth
        }
    }

    contentItem: Item {
        RowLayout {
            id: content

            readonly property int leadWidth: row.numbered ? 30 : row.coverSide
            readonly property int wordsStart: leadWidth + spacing

            anchors.fill: parent
            opacity: row.contentOpacity
            spacing: 14

            TrackNumberCell {
                Layout.preferredWidth: content.leadWidth
                Layout.fillHeight: true
                visible: row.numbered
                number: row.number
                hovered: row.hovered
                playing: row.playing
                unavailable: row.unavailable
            }

            ArtTile {
                Layout.preferredWidth: row.coverSide
                Layout.preferredHeight: row.coverSide
                visible: !row.numbered
                radius: 5
                source: row.artworkUrl
                artworkId: row.artworkId
            }

            Column {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 140

                Row {
                    id: name

                    readonly property real markSpace: mark.visible ? mark.width + spacing : 0

                    width: parent.width
                    spacing: 6

                    AppText {
                        width: Math.min(Math.ceil(implicitWidth), name.width - name.markSpace)
                        text: row.title
                        font: Theme.trackTitle
                        lineHeight: Theme.lineHeightTrackTitle
                        lineHeightMode: Text.FixedHeight
                        color: row.playing ? Theme.accentColor : row.look.text
                        elide: Text.ElideRight
                    }

                    DownloadMark {
                        id: mark

                        anchors.verticalCenter: parent.verticalCenter
                        remoteUrl: row.remoteUrl
                    }
                }

                AppText {
                    width: parent.width
                    visible: text !== ""
                    text: row.unavailable ? row.unavailableReason : row.secondLine
                    font: Theme.trackArtist
                    lineHeight: Theme.lineHeightTrackArtist
                    lineHeightMode: Text.FixedHeight
                    color: row.unavailable ? Theme.danger : row.look.quiet
                    elide: Text.ElideRight
                }
            }

            AppText {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: 100
                visible: row.showsColumn
                text: row.columnText
                font: Theme.trackAlbum
                color: row.look.quiet
                elide: Text.ElideRight
            }

            Item {
                Layout.preferredWidth: 30
                Layout.fillHeight: true

                SongHeart {
                    id: heart

                    anchors.centerIn: parent
                    song: row
                    opacity: row.liked || row.pointedAt ? 1 : 0
                }
            }

            AppText {
                Layout.preferredWidth: 46
                horizontalAlignment: Text.AlignRight
                text: row.unavailable ? "-" : row.durationText
                font: Theme.trackNumber
                color: row.look.quiet
            }

            SongMore {
                id: more

                Layout.preferredWidth: 30
                song: row
            }
        }
    }

    // Arrives in the page cascade when the page has just opened.
    CascadeIn {
        target: row.contentItem
    }
}
