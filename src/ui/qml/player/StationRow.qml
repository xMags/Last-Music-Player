import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import LastMusicPlayer

// A station to change to, beside the one that plays: its picture, name and line, and
// moving bars on the one that plays. Larger and white in the full-screen player.
T.AbstractButton {
    id: row

    required property string title
    required property string artist
    required property url artworkUrl
    required property string artworkId
    required property bool playing
    required property bool unavailable
    required property string unavailableReason

    property bool onDark: false

    readonly property int artSize: row.onDark ? 48 : 40
    readonly property color ink: row.onDark ? Theme.fullscreenText : row.playing ? Theme.accentColor : Theme.fg

    signal menuRequested(point at, bool fromKeyboard)

    implicitHeight: row.artSize + (row.onDark ? 20 : 16)
    leftPadding: row.onDark ? 10 : 8
    rightPadding: row.onDark ? 12 : 8
    text: row.title
    opacity: row.unavailable ? 0.55 : 1
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    Accessible.description: line.text
    Keys.onMenuPressed: row.menuRequested(Qt.point(width / 2, height / 2), true)

    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: eventPoint => row.menuRequested(eventPoint.position, false)
    }

    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }

    background: Rectangle {
        radius: row.onDark ? 12 : Theme.radiusMd
        color: row.onDark && row.playing ? Theme.fullscreenTabActiveFill
            : !row.hovered ? "transparent" : row.onDark ? Theme.fullscreenRowHover : Theme.hover

        FocusRing {
            shown: row.visualFocus
            controlRadius: parent.radius
            offset: -2
        }
    }

    contentItem: RowLayout {
        spacing: row.onDark ? 14 : 12

        ArtTile {
            id: art

            Layout.preferredWidth: row.artSize
            Layout.preferredHeight: row.artSize
            radius: row.onDark ? Theme.radiusMd : 6
            source: row.artworkUrl
            artworkId: row.artworkId
            onDark: row.onDark

            // For a white logo on a white panel.
            Rectangle {
                anchors.fill: parent
                visible: !row.onDark
                radius: art.radius
                color: "transparent"
                border.width: 1
                border.color: Theme.stroke
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            AppText {
                Layout.fillWidth: true
                text: row.title
                font: Theme.trackTitle
                lineHeight: Theme.lineHeightTrackTitle
                lineHeightMode: Text.FixedHeight
                color: row.ink
                elide: Text.ElideRight
            }

            AppText {
                id: line

                Layout.fillWidth: true
                visible: text !== ""
                text: row.unavailable ? row.unavailableReason : row.artist
                font: Theme.trackArtist
                lineHeight: Theme.lineHeightTrackArtist
                lineHeightMode: Text.FixedHeight
                color: row.onDark ? Theme.fullscreenSecondaryText : Theme.fgSecondary
                elide: Text.ElideRight
            }
        }

        EqBars {
            visible: row.playing
            running: row.playing && App.playerBar.playing
            color: row.ink
        }
    }
}
